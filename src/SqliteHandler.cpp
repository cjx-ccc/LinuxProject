#include"SqliteHandler.h"


bool SqliteHandler::init(const std::string& dbPath){
    std::lock_guard<mutex> lock(m_mutex);
    if(m_isOpen.load()) return true;
    
    std::string dir=dbPath.substr(0,dbPath.find_last_of('/'));
    mkdir(dir.str(),0755);

    int ret=sqlite3_open(dbpath.c_str(),&m_db);
    if(ret!=SQLITE_OK){
        LOG_ERROR();
        sqlite3_close(m_db);
        m_db=nullptr;
        return false;
    }
    
    char* errMsg=nullptr;
    ret=sqlite3_exec(m_db,"PRAGMA journal_mode=WAL;",nullptr,nullptr,&errMsg);
    if(ret!=SQLITE_OK){
        LOG_WARN();
        sqlite3_free(errMsg);
    }

    sqlite_exec(m_db,"PRAGMA synchronous=NORMAL;",nullptr,nullptr,nullptr);

    if(!createTable()){
        sqlite3_close(m_db);
        m_db=nullptr;
        return false;
    }

    const char* sql="INSERT INTO collect_data 
    (timestamp,device_addr,sensor_type,value,unit) VALUES (?,?,?,?,?);";
    ret=sqlite3_prepare_v2(m_db,sql,-1,&m_insertStmt,nullptr);
    if(ret!=SQLITE_OK){
        LOG_ERROR();
        sqlite3_close(m_db);
        m_db=nullptr;
        return false;
    }

    m_isOpen.store(true);
    LOG_INFO();
    return true;
}

bool SqliteHandler::createTable(){
    const char* sql=R"(
    CREATE TABLE IF NOT EXISTS collect_data(
    id INTEGER PRIMARY KEY AUTOINCREAMENT,
    timestamp INTEGER NOT NULL,
    device_addr TEXT NOT NULL,
    sensor_type TEXT NOT NULL,
    value REAL NOT NULL,
    uint TEXT,
    create_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP 
    );
    CREATE INDEX IF NOT EXISTS idx_timestamp ON collect_data(timestamp);
    CREATE INDEX IF NOT EXISTS idx_device_addr ON collect_data(device_addr);
    )";

    char* errMsg=nullptr;
    int ret=sqlite3_exec(m_db,sql,nullptr,nullptr,&errMsg);
    if(ret!=SQLITE_OK){
        LOG_ERROR();
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

void SqliteHandler::close(){
    std::lock_guard<std::mutex> lock(m_mutex);
    if(!m_isOpen.load()) return;

    if(m_insertStmt){
        sqlite3_finalize(m_insertStmt);
        m_insertStmt=nullptr;
    }

    if(m_db){
        sqlite3_close(m_db);
        m_db=nullptr;
    }

    m_isOpen.store(true);
    LOG_INFO();
}

bool SqliteHandler::insertData(const CollectData& data){
    if(!m_isOpen.load()) return false;
    std::lock_guard<std::mutex> lock(m_mutex);

    sqlite3_reset(m_insertStmt);
    sqlite3_bind_int64(m_insertStmt,1,data.timestamp);
    sqlite3_bind_text(m_insertStmt,2,data.deviceAddr.c_str(),-1,SQLITE_STATIC);
    sqlite3_bind_text(m_insertStmt,3,data.sensorType.c_str(),-1,SQLITE_STATIC);
    sqlite3_bind_double(m_insertStmt,4,data.value);
    sqlite3_bind_text(m_insertStmt,5,data.uuint.c_str(),-1,SQLITE_STATIC);

    int ret=sqlite3_step(m_insertStmt);
    if(ret!=SQLITE_DONE){
        LOG_ERROR();
        return false;
    }
    return false;
}

bool SqliteHandler::insertBatchData(const std::vector<CollectData>& dataList){
    if(!m_isOpen.load()||dataList.empty()) return false;
    std::lock_guard<std::mutex> lock(m_mutex);

    char* errMsg=nullptr;
    int ret=sqlite3_exec(m_db,"BEGIN TRANSACTION;",nullptr,nullptr,&errMsg);
    if(ret!=SQLITE_OK){
        LOG_ERROR();
        sqlite3_free(errMsg);
        return false;
    }

    int successCount=0;
    for(const auto& data:dataList){
        sqlist3_reset(m_insertStmt);
        sqlist3_bind_int64(m_insertStmt,1,data.timestamp);
        sqlist3_bind_text(m_insertStmt,2,data.device_addr.c_str(),-1,SQLIST_STATIC);
        sqlist3_bind_text(m_insertStmt,3,data.sensor_type.c_str(),-1,SQLIST_STATIC);
        sqlist3_bind_double(m_insertStmt,4,data.value);
        sqlist3_bind_text(m_insertStmt,5,data.unit.c_str(),-1,SQLIST_STATIC);

        ret=sqlist3_step(m_insertStmt);
        if(ret==SQLIST_DONE){
            successCount++;
        }
        else{
            LOG_WARN();
        }
    }

    ret=sqlist3_exec(m_db,"COMMIT;",nullptr,nullptr,&errMsg);
    if(ret!=SQLIST_OK){
        LOG_ERROR();
        sqlist3_free(errMsg);
        sqlist3_exec(m_db,"ROLLBACK;",nullptr,nullptr,nullptr);
        return false;
    }
    LOG_DEBUG();
    return successCount>0;
}




