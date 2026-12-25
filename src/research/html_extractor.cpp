#include "nexcomp/research/html_extractor.hpp"
#include <regex>
#include <utility>
namespace nexcomp {
namespace {
std::string decode(std::string s){
 const std::pair<const char*,const char*> entities[]={{"&amp;","&"},{"&lt;","<"},{"&gt;",">"},{"&quot;","\""},{"&#39;","'"},{"&nbsp;"," "}};
 for(auto [from,to]:entities){ std::size_t p=0; while((p=s.find(from,p))!=std::string::npos){s.replace(p,std::char_traits<char>::length(from),to);p+=std::char_traits<char>::length(to);} }
 return s;
}
std::string strip(const std::string& s){std::string out;bool tag=false;for(char c:s){if(c=='<'){tag=true;out+=' ';}else if(c=='>')tag=false;else if(!tag)out+=c;}return out;}
}
ExtractedPage extract_html(const std::string& html){
 ExtractedPage page; std::smatch m;
 if(std::regex_search(html,m,std::regex(R"(<title[^>]*>([\\s\\S]*?)</title>)",std::regex::icase))) page.title=decode(strip(m[1].str()));
 auto content=std::regex_replace(html,std::regex(R"(<(script|style|noscript|svg)[^>]*>[\\s\\S]*?</\\1>)",std::regex::icase)," ");
 page.text=decode(strip(content));
 page.text=std::regex_replace(page.text,std::regex(R"([\\t\\r ]+)")," ");
 page.text=std::regex_replace(page.text,std::regex(R"(\\n\\s*\\n+)"),"\\n");
 return page;
}
}
