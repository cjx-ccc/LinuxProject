#pragma once
#include <string>
#include <atomic>
#include <mutex>
#include <memory>
#include <vector>
#include "IParser.h"
#include <sqlite3.h>

class SqliteHandler {
public:
    static SqliteHandler& getInstance() {
        static SqliteHandler instance;
        return instance;
    }

    // 初始化数据库
    bool init(const std::string& dbPath);
    void close();
    bool isOpen() const { return isOpen_; }

    // 插入数据
    bool insertData(const CollectData& data);
    bool insertBatchData(const std::vector<CollectData>& dataList);

private:
    SqliteHandler() : db_(nullptr), insertStmt_(nullptr), isOpen_(false) {}
    ~SqliteHandler() { close(); }

    // 禁止拷贝
    SqliteHandler(const SqliteHandler&) = delete;
    SqliteHandler& operator=(const SqliteHandler&) = delete;

    // 创建数据表
    bool createTable();

    // SQLite句柄RAII管理
    struct Sqlite3Deleter {
        void operator()(sqlite3* db) const {
            if (db) {
                sqlite3_close(db);
            }
        }
    };

    struct Sqlite3StmtDeleter {
        void operator()(sqlite3_stmt* stmt) const {
            if (stmt) {
                sqlite3_finalize(stmt);
            }
        }
    };

    std::unique_ptr<sqlite3, Sqlite3Deleter> db_;
    std::unique_ptr<sqlite3_stmt, Sqlite3StmtDeleter> insertStmt_;
    std::atomic<bool> isOpen_;
    std::mutex mutex_;
};