#include "AttendanceManager.h"
#include "Logger.h"
#include "Security.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>

#include <sqlite3.h>

namespace fas {

namespace {
std::string dateOffsetIso(const std::string& baseDateIso, int daysOffset) {
    std::tm tmBuf{};
    std::istringstream iss(baseDateIso);
    iss >> std::get_time(&tmBuf, "%Y-%m-%d");
    tmBuf.tm_hour = 12;
    std::time_t t = std::mktime(&tmBuf);
    if (t == -1) return baseDateIso;
    t += static_cast<std::time_t>(daysOffset) * 86400;
    std::tm outTm{};
#ifdef _WIN32
    localtime_s(&outTm, &t);
#else
    localtime_r(&t, &outTm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&outTm, "%Y-%m-%d");
    return oss.str();
}
} // namespace

AttendanceManager::AttendanceManager(DatabaseManager& db) : m_db(db) {}

bool AttendanceManager::isAlreadyMarked(const std::string& userId, const std::string& dateIso) const {
    const std::string date = dateIso.empty() ? DatabaseManager::currentDateIso() : dateIso;
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT 1 FROM Attendance WHERE user_id = ? AND attendance_date = ? LIMIT 1;"
    );
    if (!stmt.valid()) return false;
    stmt.bindText(1, userId);
    stmt.bindText(2, date);
    return stmt.step() == SQLITE_ROW;
}

AttendanceMarkResult AttendanceManager::markAttendance(const std::string& userId,
                                                       double similarityScore,
                                                       const std::string& lateCutoffTime,
                                                       const std::string& overrideDate,
                                                       const std::string& overrideTime) {
    AttendanceMarkResult res;
    res.userId = userId;
    res.date = overrideDate.empty() ? DatabaseManager::currentDateIso() : overrideDate;
    res.checkInTime = overrideTime.empty() ? DatabaseManager::currentTimeIso() : overrideTime;

    if (!lateCutoffTime.empty() && res.checkInTime > lateCutoffTime) {
        res.status = "Late";
    } else {
        res.status = "Present";
    }

    bool txOk = m_db.runInTransaction([&](DatabaseManager& db) {
        // 1. Verify user exists and fetch full name
        auto uStmt = db.prepare("SELECT full_name FROM Users WHERE user_id = ? LIMIT 1;");
        if (!uStmt.valid()) {
            res.outcome = AttendanceMarkOutcome::DatabaseError;
            res.message = "Database error checking user.";
            return false;
        }
        uStmt.bindText(1, userId);
        if (uStmt.step() != SQLITE_ROW) {
            res.outcome = AttendanceMarkOutcome::UserNotFound;
            res.message = "User ID '" + userId + "' is not registered.";
            return false;
        }
        res.fullName = uStmt.columnText(0);

        // 2. Check existing attendance inside BEGIN IMMEDIATE transaction
        auto cStmt = db.prepare(
            "SELECT attendance_id, check_in_time, status FROM Attendance "
            "WHERE user_id = ? AND attendance_date = ? LIMIT 1;"
        );
        if (!cStmt.valid()) {
            res.outcome = AttendanceMarkOutcome::DatabaseError;
            res.message = "Database error checking existing attendance.";
            return false;
        }
        cStmt.bindText(1, userId);
        cStmt.bindText(2, res.date);
        if (cStmt.step() == SQLITE_ROW) {
            res.outcome = AttendanceMarkOutcome::AlreadyMarked;
            res.attendanceId = cStmt.columnInt64(0);
            res.checkInTime = cStmt.columnText(1);
            res.status = cStmt.columnText(2);
            res.message = "Attendance Already Marked (" + res.checkInTime + ")";
            return false; // Rollback no-op read transaction
        }

        // 3. Insert new attendance record (UNIQUE constraint also guards against races)
        auto iStmt = db.prepare(
            "INSERT INTO Attendance (user_id, attendance_date, check_in_time, status, similarity_score) "
            "VALUES (?, ?, ?, ?, ?);"
        );
        if (!iStmt.valid()) {
            res.outcome = AttendanceMarkOutcome::DatabaseError;
            res.message = "Database error preparing attendance insert.";
            return false;
        }
        iStmt.bindText(1, userId);
        iStmt.bindText(2, res.date);
        iStmt.bindText(3, res.checkInTime);
        iStmt.bindText(4, res.status);
        iStmt.bindDouble(5, similarityScore);

        int rc = iStmt.step();
        if (rc == SQLITE_CONSTRAINT || rc == SQLITE_CONSTRAINT_UNIQUE) {
            res.outcome = AttendanceMarkOutcome::AlreadyMarked;
            res.message = "Attendance Already Marked";
            return false;
        }
        if (rc != SQLITE_DONE) {
            res.outcome = AttendanceMarkOutcome::DatabaseError;
            res.message = "Database error inserting attendance: " + db.lastError();
            return false;
        }

        res.attendanceId = sqlite3_last_insert_rowid(db.rawHandle());
        res.outcome = AttendanceMarkOutcome::Marked;
        res.message = "Attendance marked as " + res.status + " at " + res.checkInTime;
        return true;
    });

    if (txOk && res.outcome == AttendanceMarkOutcome::Marked) {
        Logger::info("Attendance", "Marked " + res.status + " for " + res.userId +
                                   " (" + res.fullName + ") on " + res.date + " at " + res.checkInTime);
    }
    return res;
}

std::vector<AttendanceRecord> AttendanceManager::queryRecords(const AttendanceFilter& filter) const {
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    std::string sql =
        "SELECT a.attendance_id, a.user_id, u.full_name, u.department, "
        "       a.attendance_date, a.check_in_time, a.status, a.similarity_score "
        "FROM Attendance a "
        "INNER JOIN Users u ON a.user_id = u.user_id "
        "WHERE 1=1 ";

    if (!filter.userId.empty()) {
        sql += "AND a.user_id = ? ";
    }
    if (!filter.searchText.empty()) {
        sql += "AND (a.user_id LIKE ? OR u.full_name LIKE ?) ";
    }
    if (!filter.startDate.empty()) {
        sql += "AND a.attendance_date >= ? ";
    }
    if (!filter.endDate.empty()) {
        sql += "AND a.attendance_date <= ? ";
    }
    if (!filter.department.empty()) {
        sql += "AND u.department = ? ";
    }
    if (!filter.status.empty()) {
        sql += "AND a.status = ? ";
    }
    sql += "ORDER BY a.attendance_date DESC, a.check_in_time DESC, a.attendance_id DESC;";

    auto stmt = m_db.prepare(sql);
    if (!stmt.valid()) return {};

    int idx = 1;
    if (!filter.userId.empty()) {
        stmt.bindText(idx++, filter.userId);
    }
    if (!filter.searchText.empty()) {
        std::string pattern = "%" + filter.searchText + "%";
        stmt.bindText(idx++, pattern);
        stmt.bindText(idx++, pattern);
    }
    if (!filter.startDate.empty()) {
        stmt.bindText(idx++, filter.startDate);
    }
    if (!filter.endDate.empty()) {
        stmt.bindText(idx++, filter.endDate);
    }
    if (!filter.department.empty()) {
        stmt.bindText(idx++, filter.department);
    }
    if (!filter.status.empty()) {
        stmt.bindText(idx++, filter.status);
    }

    std::vector<AttendanceRecord> out;
    while (stmt.step() == SQLITE_ROW) {
        AttendanceRecord rec;
        rec.attendanceId = stmt.columnInt64(0);
        rec.userId = stmt.columnText(1);
        rec.fullName = stmt.columnText(2);
        rec.department = stmt.columnText(3);
        rec.attendanceDate = stmt.columnText(4);
        rec.checkInTime = stmt.columnText(5);
        rec.status = stmt.columnText(6);
        rec.similarityScore = stmt.columnDouble(7);
        out.push_back(std::move(rec));
    }
    return out;
}

std::vector<AttendanceRecord> AttendanceManager::getUserHistory(const std::string& userId) const {
    AttendanceFilter f;
    f.userId = userId;
    return queryRecords(f);
}

DashboardStats AttendanceManager::getDashboardStats(const std::string& todayIso) const {
    const std::string today = todayIso.empty() ? DatabaseManager::currentDateIso() : todayIso;
    DashboardStats stats;

    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());

    // Total registered users
    {
        auto stmt = m_db.prepare("SELECT COUNT(*) FROM Users;");
        if (stmt.valid() && stmt.step() == SQLITE_ROW) {
            stats.totalUsers = stmt.columnInt(0);
        }
    }

    // Today's present & late breakdown
    {
        auto stmt = m_db.prepare(
            "SELECT status, COUNT(*) FROM Attendance WHERE attendance_date = ? GROUP BY status;"
        );
        if (stmt.valid()) {
            stmt.bindText(1, today);
            while (stmt.step() == SQLITE_ROW) {
                std::string st = stmt.columnText(0);
                int count = stmt.columnInt(1);
                if (st == "Present") stats.presentToday += count;
                else if (st == "Late") stats.lateToday += count;
            }
        }
    }
    int totalCheckedInToday = stats.presentToday + stats.lateToday;
    stats.absentToday = std::max(0, stats.totalUsers - totalCheckedInToday);
    stats.attendancePercentage = (stats.totalUsers > 0)
        ? (static_cast<double>(totalCheckedInToday) * 100.0 / static_cast<double>(stats.totalUsers))
        : 0.0;

    // Recent attendance activity (latest 10 entries)
    {
        auto stmt = m_db.prepare(
            "SELECT a.attendance_id, a.user_id, u.full_name, u.department, "
            "       a.attendance_date, a.check_in_time, a.status, a.similarity_score "
            "FROM Attendance a "
            "INNER JOIN Users u ON a.user_id = u.user_id "
            "ORDER BY a.attendance_date DESC, a.check_in_time DESC, a.attendance_id DESC "
            "LIMIT 10;"
        );
        if (stmt.valid()) {
            while (stmt.step() == SQLITE_ROW) {
                AttendanceRecord rec;
                rec.attendanceId = stmt.columnInt64(0);
                rec.userId = stmt.columnText(1);
                rec.fullName = stmt.columnText(2);
                rec.department = stmt.columnText(3);
                rec.attendanceDate = stmt.columnText(4);
                rec.checkInTime = stmt.columnText(5);
                rec.status = stmt.columnText(6);
                rec.similarityScore = stmt.columnDouble(7);
                stats.recentActivity.push_back(std::move(rec));
            }
        }
    }

    // Last 30 days map (and slice last 7 days from it)
    std::string start30 = dateOffsetIso(today, -29);
    std::map<std::string, DailyStat> dailyMap;
    for (int i = -29; i <= 0; ++i) {
        std::string d = dateOffsetIso(today, i);
        DailyStat ds;
        ds.date = d;
        ds.totalRegistered = stats.totalUsers;
        dailyMap[d] = ds;
    }
    {
        auto stmt = m_db.prepare(
            "SELECT attendance_date, status, COUNT(*) FROM Attendance "
            "WHERE attendance_date >= ? AND attendance_date <= ? "
            "GROUP BY attendance_date, status;"
        );
        if (stmt.valid()) {
            stmt.bindText(1, start30);
            stmt.bindText(2, today);
            while (stmt.step() == SQLITE_ROW) {
                std::string d = stmt.columnText(0);
                std::string st = stmt.columnText(1);
                int c = stmt.columnInt(2);
                auto it = dailyMap.find(d);
                if (it != dailyMap.end()) {
                    if (st == "Present") it->second.presentCount += c;
                    else if (st == "Late") it->second.lateCount += c;
                }
            }
        }
    }
    for (const auto& [dateKey, ds] : dailyMap) {
        stats.last30Days.push_back(ds);
    }
    if (stats.last30Days.size() >= 7) {
        stats.last7Days.assign(stats.last30Days.end() - 7, stats.last30Days.end());
    } else {
        stats.last7Days = stats.last30Days;
    }

    // Department breakdown
    {
        auto stmt = m_db.prepare(
            "SELECT CASE WHEN u.department = '' THEN 'Unassigned' ELSE u.department END AS dept, "
            "       COUNT(DISTINCT u.user_id) AS total_users, "
            "       COUNT(DISTINCT CASE WHEN a.attendance_date = ? AND a.status IN ('Present','Late') "
            "                           THEN u.user_id END) AS present_today "
            "FROM Users u "
            "LEFT JOIN Attendance a ON u.user_id = a.user_id "
            "GROUP BY dept "
            "ORDER BY total_users DESC, dept ASC;"
        );
        if (stmt.valid()) {
            stmt.bindText(1, today);
            while (stmt.step() == SQLITE_ROW) {
                DepartmentStat ds;
                ds.department = stmt.columnText(0);
                ds.totalUsers = stmt.columnInt(1);
                ds.presentToday = stmt.columnInt(2);
                stats.departmentBreakdown.push_back(std::move(ds));
            }
        }
    }

    return stats;
}

OperationResult AttendanceManager::exportToCsv(const std::vector<AttendanceRecord>& records,
                                               const std::string& filePath) const {
    if (filePath.empty()) {
        return {false, "Export file path is empty."};
    }

    std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    std::ofstream out(p, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return {false, "Could not open file for writing: " + filePath};
    }

    out << "Attendance ID,User ID,Full Name,Department,Date,Check-In Time,Status,Similarity Score\n";
    for (const auto& r : records) {
        std::ostringstream scoreStream;
        scoreStream << std::fixed << std::setprecision(4) << r.similarityScore;

        out << r.attendanceId << ','
            << Security::escapeCsvField(r.userId) << ','
            << Security::escapeCsvField(r.fullName) << ','
            << Security::escapeCsvField(r.department) << ','
            << Security::escapeCsvField(r.attendanceDate) << ','
            << Security::escapeCsvField(r.checkInTime) << ','
            << Security::escapeCsvField(r.status) << ','
            << scoreStream.str() << '\n';
    }
    out.flush();
    if (!out.good()) {
        return {false, "I/O error while writing CSV export file."};
    }
    return {true, "Exported " + std::to_string(records.size()) + " record(s) to " + filePath};
}

std::vector<UserRecord> AttendanceManager::getAbsentUsers(const std::string& dateIso) const {
    const std::string date = dateIso.empty() ? DatabaseManager::currentDateIso() : dateIso;
    std::lock_guard<std::recursive_mutex> lock(m_db.mutex());
    auto stmt = m_db.prepare(
        "SELECT u.user_id, u.full_name, u.department, u.email, u.phone, "
        "       u.consent_given, COALESCE(u.consent_at, ''), u.registered_at "
        "FROM Users u "
        "WHERE NOT EXISTS ( "
        "    SELECT 1 FROM Attendance a "
        "    WHERE a.user_id = u.user_id AND a.attendance_date = ? "
        ") "
        "ORDER BY u.department ASC, u.full_name COLLATE NOCASE ASC;"
    );
    std::vector<UserRecord> absent;
    if (!stmt.valid()) return absent;
    stmt.bindText(1, date);
    while (stmt.step() == SQLITE_ROW) {
        UserRecord rec;
        rec.userId = stmt.columnText(0);
        rec.fullName = stmt.columnText(1);
        rec.department = stmt.columnText(2);
        rec.email = stmt.columnText(3);
        rec.phone = stmt.columnText(4);
        rec.consentGiven = stmt.columnInt(5) != 0;
        rec.consentAt = stmt.columnText(6);
        rec.registeredAt = stmt.columnText(7);
        absent.push_back(std::move(rec));
    }
    return absent;
}

} // namespace fas
