#include "nexcomp/core/knowledge_base.hpp"
#include <sqlite3.h>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <stdexcept>
namespace nexcomp {
namespace {
void check(int rc,sqlite3* db,const char* op){if(rc!=SQLITE_OK&&rc!=SQLITE_DONE&&rc!=SQLITE_ROW)throw std::runtime_error(std::string(op)+": "+sqlite3_errmsg(db));}
std::string now_utc(){auto now=std::chrono::system_clock::now();auto t=std::chrono::system_clock::to_time_t(now);std::tm tm{};
#ifdef _WIN32
 gmtime_s(&tm,&t);
#else
 gmtime_r(&t,&tm);
#endif
 std::ostringstream out;out<<std::put_time(&tm,"%Y-%m-%dT%H:%M:%SZ");return out.str();}
std::string col(sqlite3_stmt* s,int i){auto* p=sqlite3_column_text(s,i);return p?reinterpret_cast<const char*>(p):"";}
}
KnowledgeBase::KnowledgeBase(const std::string& path){
 auto parent=std::filesystem::path(path).parent_path();if(!parent.empty())std::filesystem::create_directories(parent);
 if(sqlite3_open(path.c_str(),&db_)!=SQLITE_OK){std::string message=db_?sqlite3_errmsg(db_):"sqlite3_open failed";if(db_){sqlite3_close(db_);db_=nullptr;}throw std::runtime_error(message);}
 const char* schema=
 "CREATE TABLE IF NOT EXISTS documents(id INTEGER PRIMARY KEY,url TEXT NOT NULL UNIQUE,title TEXT NOT NULL,body TEXT NOT NULL,fetched_at TEXT NOT NULL);"
 "CREATE VIRTUAL TABLE IF NOT EXISTS documents_fts USING fts5(title,body,content='documents',content_rowid='id');"
 "CREATE TRIGGER IF NOT EXISTS documents_ai AFTER INSERT ON documents BEGIN INSERT INTO documents_fts(rowid,title,body) VALUES(new.id,new.title,new.body); END;"
 "CREATE TRIGGER IF NOT EXISTS documents_ad AFTER DELETE ON documents BEGIN INSERT INTO documents_fts(documents_fts,rowid,title,body) VALUES('delete',old.id,old.title,old.body); END;"
 "CREATE TRIGGER IF NOT EXISTS documents_au AFTER UPDATE ON documents BEGIN INSERT INTO documents_fts(documents_fts,rowid,title,body) VALUES('delete',old.id,old.title,old.body); INSERT INTO documents_fts(rowid,title,body) VALUES(new.id,new.title,new.body); END;";
 char* error=nullptr;if(sqlite3_exec(db_,schema,nullptr,nullptr,&error)!=SQLITE_OK){std::string msg=error?error:"Schema error";sqlite3_free(error);throw std::runtime_error(msg);}
}
KnowledgeBase::~KnowledgeBase(){if(db_)sqlite3_close(db_);}
bool KnowledgeBase::save(const std::string& url,const std::string& title,const std::string& body){
 if(body.size()<200)return false;sqlite3_stmt* s=nullptr;
 check(sqlite3_prepare_v2(db_,"INSERT INTO documents(url,title,body,fetched_at) VALUES(?,?,?,?) ON CONFLICT(url) DO UPDATE SET title=excluded.title,body=excluded.body,fetched_at=excluded.fetched_at WHERE documents.body<>excluded.body",-1,&s,nullptr),db_,"prepare save");
 sqlite3_bind_text(s,1,url.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_text(s,2,title.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_text(s,3,body.c_str(),-1,SQLITE_TRANSIENT);
 auto ts=now_utc();sqlite3_bind_text(s,4,ts.c_str(),-1,SQLITE_TRANSIENT);check(sqlite3_step(s),db_,"save");bool changed=sqlite3_changes(db_)>0;sqlite3_finalize(s);return changed;
}
std::vector<Document> KnowledgeBase::search(const std::string& q,std::size_t limit)const{
 std::vector<Document> out;sqlite3_stmt* s=nullptr;check(sqlite3_prepare_v2(db_,"SELECT d.id,d.url,d.title,d.body,d.fetched_at FROM documents_fts JOIN documents d ON d.id=documents_fts.rowid WHERE documents_fts MATCH ? ORDER BY bm25(documents_fts) LIMIT ?",-1,&s,nullptr),db_,"prepare search");
 sqlite3_bind_text(s,1,q.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_int(s,2,static_cast<int>(limit));int rc;
 while((rc=sqlite3_step(s))==SQLITE_ROW)out.push_back({sqlite3_column_int(s,0),col(s,1),col(s,2),col(s,3),col(s,4)});
 if(rc!=SQLITE_DONE){sqlite3_finalize(s);check(rc,db_,"search");}sqlite3_finalize(s);return out;
}
std::vector<Document> KnowledgeBase::list(std::size_t limit)const{
 std::vector<Document> out;sqlite3_stmt* s=nullptr;check(sqlite3_prepare_v2(db_,"SELECT id,url,title,body,fetched_at FROM documents ORDER BY fetched_at DESC LIMIT ?",-1,&s,nullptr),db_,"prepare list");sqlite3_bind_int(s,1,static_cast<int>(limit));while(sqlite3_step(s)==SQLITE_ROW)out.push_back({sqlite3_column_int(s,0),col(s,1),col(s,2),col(s,3),col(s,4)});sqlite3_finalize(s);return out;
}
std::pair<std::size_t,std::size_t> KnowledgeBase::stats()const{
 sqlite3_stmt* s=nullptr;check(sqlite3_prepare_v2(db_,"SELECT COUNT(*),COALESCE(SUM(length(body)),0) FROM documents",-1,&s,nullptr),db_,"prepare stats");std::pair<std::size_t,std::size_t> v{};if(sqlite3_step(s)==SQLITE_ROW)v={static_cast<std::size_t>(sqlite3_column_int64(s,0)),static_cast<std::size_t>(sqlite3_column_int64(s,1))};sqlite3_finalize(s);return v;
}
}
