#pragma once


class SqliteHandler{
public:
    static SqliteHandler& getInstance(){
        static SqliteHandler instance;
        return instance;
    }

    bool init(const std::string& dbPath);
    void close();
    bool insertData(const CollectData& data);
    bool insertBatchData(const std::vector<CollectData>& dataList);
    bool isOpen() const {return m_isOpen.load();}

private:
    SqliteHandler()=default;
    ~SqliteHandler(){close();}
    bool createTable();

    sqlite3* m_db=nullptr;
    std::atomic<bool> m_isOpen{false};
    std::mutex m_mutex;
    sqlite3_stmt* m_insertStmt=nullptr;
}