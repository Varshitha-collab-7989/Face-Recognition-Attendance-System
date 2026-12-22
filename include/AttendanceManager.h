#pragma once

#include "DatabaseManager.h"
#include "Types.h"

#include <string>
#include <vector>

namespace fas {

class AttendanceManager {
public:
    explicit AttendanceManager(DatabaseManager& db);

    // Atomically marks attendance for userId on date (defaults to today).
    // Uses BEGIN IMMEDIATE transaction + UNIQUE(user_id, attendance_date) constraint
    // so concurrent threads/requests cannot create duplicate rows.
    AttendanceMarkResult markAttendance(const std::string& userId,
                                        double similarityScore,
                                        const std::string& lateCutoffTime = "09:15:00",
                                        const std::string& overrideDate = "",
                                        const std::string& overrideTime = "");

    bool isAlreadyMarked(const std::string& userId, const std::string& dateIso = "") const;

    std::vector<AttendanceRecord> queryRecords(const AttendanceFilter& filter = {}) const;
    std::vector<AttendanceRecord> getUserHistory(const std::string& userId) const;
    DashboardStats getDashboardStats(const std::string& todayIso = "") const;

    OperationResult exportToCsv(const std::vector<AttendanceRecord>& records,
                                const std::string& filePath) const;

    // Convenience helper to compute absent users for a given date.
    std::vector<UserRecord> getAbsentUsers(const std::string& dateIso = "") const;

private:
    DatabaseManager& m_db;
};

} // namespace fas
