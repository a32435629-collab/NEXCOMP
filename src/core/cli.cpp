#include "nexcomp/core/cli.hpp"
#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/html_extractor.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
namespace nexcomp {
namespace {
std::string db_path(){if(auto* p=std::getenv("NEXCOMP_DB"))return p;
#ifdef _WIN32
 if(auto* p=std::getenv("USERPROFILE"))return (std::filesystem::path(p)/".nexcomp"/"knowledge.db").string();
#endif
 if(auto* p=std::getenv("HOME"))return (std::filesystem::path(p)/".nexcomp"/"knowledge.db").string();return "nexcomp-knowledge.db";}
void help(){std::cout<<"NEXCOMP 0.1.0 - native C++20 research assistant\n\nCommands:\n  nexcomp study <url>   Download and index a public page\n  nexcomp ask <query>   Search local knowledge\n  nexcomp sources       List indexed pages\n  nexcomp stats         Show database statistics\n  nexcomp --version     Show version\n";}
}
int run_cli(int argc,char** argv){
 if(argc<2){help();return 0;}std::string cmd=argv[1];
 if(cmd=="--help"||cmd=="-h"||cmd=="help"){help();return 0;}
 if(cmd=="--version"||cmd=="version"){std::cout<<"NEXCOMP 0.1.0 (C++20)\n";return 0;}
 try{KnowledgeBase db(db_path());
  if(cmd=="study"){if(argc<3){std::cerr<<"Usage: nexcomp study <url>\n";return 2;}std::string url=argv[2];std::cout<<"[NEXCOMP] Fetching "<<url<<"\n";auto response=HttpClient{}.get(url);if(response.status<200||response.status>=300)throw std::runtime_error("HTTP status "+std::to_string(response.status));auto page=extract_html(response.body);if(db.save(url,page.title.empty()?url:page.title,page.text))std::cout<<"Indexed: "<<page.title<<"\n";else std::cout<<"Skipped: duplicate or insufficient text\n";return 0;}
  if(cmd=="ask"){if(argc<3){std::cerr<<"Usage: nexcomp ask <query>\n";return 2;}std::string q;for(int i=2;i<argc;++i){if(!q.empty())q+=' ';q+=argv[i];}auto rows=db.search(q);if(rows.empty())std::cout<<"No matching sources. Add a page with: nexcomp study <url>\n";for(const auto& d:rows)std::cout<<"\n["<<d.id<<"] "<<d.title<<"\n"<<d.url<<"\n"<<d.body.substr(0,1200)<<"\n";return 0;}
  if(cmd=="sources"){for(const auto& d:db.list())std::cout<<"#"<<d.id<<" "<<d.title<<"\n  "<<d.url<<"\n";return 0;}
  if(cmd=="stats"){auto [count,bytes]=db.stats();std::cout<<"Documents: "<<count<<"\nStored text: "<<bytes<<" bytes\n";return 0;}
  help();return 2;
 }catch(const std::exception& e){std::cerr<<"[NEXCOMP] Error: "<<e.what()<<"\n";return 1;}
}
}
