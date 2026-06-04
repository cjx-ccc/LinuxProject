#include "SqliteHandler.h"
#include "Logger.h"
#include <cstring>
#include <cerrno>
#include <sys/stat.h>

namespace {

bool mkdirRecursive(const std::string& dirPath)
{
    if (dirPath.empty() || dirPath == ".") return true;
    std::string cur;
    cur.reserve(dirPath.size());
    for (size_t i = 0; i < dirPath.size(); ++i)
    {
        cur.push_back(dirPath[i]);
        if (dirPath[i] == '/' && cur.size() > 1)
        {
            std::string part(cur.begin(), cur.end() - 1);
            if (!part.empty() && part != "." && part != "..")
            {
                if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) return false;
            }
        }
    }
    if (!cur.empty())
    {
        if (mkdir(cur.c_str(), 0755) != 0 && errno != EEXIST) return false;
    }
    return true;
}

bool ensureDbParentDir(const std::string& dbPath)
{
    const std::size_t pos = dbPath.find_last_of('/');
    if (pos == std::string::npos || pos == 0) return true;
    return mkdirRecursive(dbPath.substr(0, pos));
}

} // namespace

bool SqliteHandler::init(const std::string& dbPath) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (isOpen_) {
        return true;
    }

    if (!ensureDbParentDir(dbPath))
    {
        LOG_ERROR("create database directory failed: errno=%d", errno);
        return false;
    }

    sqlite3* db = nullptr;
    int rc = sqlite3_open(dbPath.c_str(), &db);
    if (rc != SQLITE_OK) {
        LOG_ERROR("sqlite3_open failed: %s", sqlite3_errmsg(db));
        sqlite3_close(db);
        return false;
    }

    db_.reset(db);

    sqlite3_busy_timeout(db_.get(), 8000);

    char* errMsg = nullptr;
    rc = sqlite3_exec(db_.get(), "PRAGMA journal_mode=WAL;", nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK)
    {
        LOG_ERROR("sqlite PRAGMA journal_mode failed: %s", errMsg ? errMsg : sqlite3_errmsg(db_.get()));
        sqlite3_free(errMsg);
        db_.reset();
        return false;
    }
    sqlite3_free(errMsg);
    errMsg = nullptr;

    rc = sqlite3_exec(db_.get(), "PRAGMA synchronous=NORMAL;", nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK)
    {
        LOG_ERROR("sqlite PRAGMA synchronous failed: %s", errMsg ? errMsg : sqlite3_errmsg(db_.get()));
        sqlite3_free(errMsg);
        db_.reset();
        return false;
    }
    sqlite3_free(errMsg);

    if (!createTable()) {
        db_.reset();
        return false;
    }

    // 预编译插入语句
    const char* sql = "INSERT INTO collect_data (timestamp, device_addr, sensor_type, value, unit, is_valid) VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    rc = sqlite3_prepare_v2(db_.get(), sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        LOG_ERROR("sqlite3_prepare_v2 failed: %s", sqlite3_errmsg(db_.get()));
        db_.reset();
        return false;
    }

    insertStmt_.reset(stmt);
    isOpen_ = true;
    LOG_INFO("sqlite database initialized: %s", dbPath.c_str());
    return true;
}

void SqliteHandler::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!isOpen_) {
        return;
    }

    insertStmt_.reset();
    db_.reset();
    isOpen_ = false;
    LOG_INFO("sqlite database closed");
}

bool SqliteHandler::createTable() {
    const char* sql = "CREATE TABLE IF NOT EXISTS collect_data ("
                      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                      "timestamp INTEGER NOT NULL,"
                      "device_addr TEXT NOT NULL,"
                      "sensor_type TEXT NOT NULL,"
                      "value REAL NOT NULL,"
                      "unit TEXT,"
                      "is_valid INTEGER NOT NULL);";

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_.get(), sql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        LOG_ERROR("create table failed: %s", errMsg);
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

bool SqliteHandler::insertData(const CollectData& data) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!isOpen_ || !insertStmt_) {
        return false;
    }

    sqlite3_reset(insertStmt_.get());
    sqlite3_bind_int64(insertStmt_.get(), 1, data.timestamp);
    sqlite3_bind_text(insertStmt_.get(), 2, data.deviceAddr.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(insertStmt_.get(), 3, data.sensorType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(insertStmt_.get(), 4, data.value);
    sqlite3_bind_text(insertStmt_.get(), 5, data.unit.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(insertStmt_.get(), 6, data.isValid ? 1 : 0);

    int rc = sqlite3_step(insertStmt_.get());
    return rc == SQLITE_DONE;
}

bool SqliteHandler::insertBatchData(const std::vector<CollectData>& dataList) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!isOpen_ || !insertStmt_ || dataList.empty()) {
        return false;
    }

    // 开启事务
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_.get(), "BEGIN TRANSACTION;", nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        LOG_ERROR("begin transaction failed: %s", errMsg);
        sqlite3_free(errMsg);
        return false;
    }

    for (const auto& data : dataList) {
        sqlite3_reset(insertStmt_.get());
        sqlite3_bind_int64(insertStmt_.get(), 1, data.timestamp);
        sqlite3_bind_text(insertStmt_.get(), 2, data.deviceAddr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(insertStmt_.get(), 3, data.sensorType.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(insertStmt_.get(), 4, data.value);
        sqlite3_bind_text(insertStmt_.get(), 5, data.unit.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(insertStmt_.get(), 6, data.isValid ? 1 : 0);

        rc = sqlite3_step(insertStmt_.get());
        if (rc != SQLITE_DONE) {
            LOG_ERROR("insert data failed: %s", sqlite3_errmsg(db_.get()));
            sqlite3_exec(db_.get(), "ROLLBACK;", nullptr, nullptr, nullptr);
            return false;
        }
    }

    // 提交事务
    rc = sqlite3_exec(db_.get(), "COMMIT;", nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        LOG_ERROR("commit transaction failed: %s", errMsg);
        sqlite3_free(errMsg);
        sqlite3_exec(db_.get(), "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }

    return true;
}