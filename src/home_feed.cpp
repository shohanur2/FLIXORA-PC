#include "home_feed.h"
#include <windows.h>
#include <winhttp.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <memory>
#include <shlobj.h>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"gdiplus.lib")
using namespace Gdiplus;
using namespace winrt::Windows::Data::Json;
namespace {
struct Media { std::wstring id,title,cover,backdrop,rating,year,genre,description; };
struct Section { std::wstring title; bool banner=false,ranked=false; std::vector<Media> items; };
std::mutex gate;
std::vector<Section> sections;
std::vector<Media> heroes;
std::wstring cacheRoot;
ULONG_PTR gdipToken=0;
bool loading=false;
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);if(n<=1)return {};std::wstring o((size_t)n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,o.data(),n);o.resize((size_t)n-1);return o;}
std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);if(n<=1)return {};std::string o((size_t)n,'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,o.data(),n,nullptr,nullptr);o.resize((size_t)n-1);return o;}
std::wstring field(JsonObject o,const wchar_t* k){try{auto value=o.GetNamedString(k,L"");return std::wstring(value.c_str());}catch(...){return {};}}
bool boolean(JsonObject o,const wchar_t* k){try{return o.GetNamedBoolean(k);}catch(...){return false;}}
std::wstring appDir(){PWSTR p=nullptr;SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p);std::wstring root=p? p:L".";CoTaskMemFree(p);return root+L"\\FLIXORA";}
std::wstring urlName(const std::wstring& u){return std::to_wstring(std::hash<std::wstring>{}(u))+L".img";}
std::wstring fetchImage(const std::wstring& url){
 if(url.empty()||url.find(L"https://")!=0&&url.find(L"http://")!=0)return {};
 auto path=cacheRoot+L"\\images\\"+urlName(url);if(std::filesystem::exists(path))return path;
 URL_COMPONENTS c{};c.dwStructSize=sizeof(c);c.dwSchemeLength=c.dwHostNameLength=c.dwUrlPathLength=c.dwExtraInfoLength=(DWORD)-1;
 if(!WinHttpCrackUrl(url.c_str(),0,0,&c))return {};
 std::wstring host(c.lpszHostName,c.dwHostNameLength),resource(c.lpszUrlPath,c.dwUrlPathLength);
 if(c.dwExtraInfoLength)resource.append(c.lpszExtraInfo,c.dwExtraInfoLength);
 HINTERNET s=WinHttpOpen(L"FLIXORA/Windows",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
 if(!s)return {};HINTERNET conn=WinHttpConnect(s,host.c_str(),c.nPort,0);
 HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",resource.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,c.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):nullptr;
 std::vector<char> bytes;
 if(req&&WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(req,nullptr)){
 DWORD avail=0;do{avail=0;if(!WinHttpQueryDataAvailable(req,&avail)||!avail)break;size_t old=bytes.size();bytes.resize(old+avail);DWORD got=0;if(!WinHttpReadData(req,bytes.data()+old,avail,&got)){bytes.resize(old);break;}bytes.resize(old+got);}while(avail);
 }
 if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);WinHttpCloseHandle(s);
 if(bytes.empty())return {};std::ofstream f(path,std::ios::binary);f.write(bytes.data(),bytes.size());return path;
}
void load(){
 winrt::init_apartment(winrt::apartment_type::multi_threaded);
 std::filesystem::create_directories(cacheRoot+L"\\images");
 auto feed=cacheRoot+L"\\home.json";
 HMODULE dll=LoadLibraryW(L"sparkbox_ffi.dll");
 if(!dll)return;
 using Home=char*(*)();using Free=void(*)(char*);
 auto home=(Home)GetProcAddress(dll,"sparkbox_home");auto release=(Free)GetProcAddress(dll,"sparkbox_free_string");
 if(!home||!release){FreeLibrary(dll);return;}
 char* raw=home();if(!raw){FreeLibrary(dll);return;}
 std::string json(raw);release(raw);FreeLibrary(dll);
 std::ofstream out(feed,std::ios::binary);out<<json;out.close();
 try{
 auto root=JsonObject::Parse(winrt::to_hstring(json));if(!root.GetNamedBoolean(L"ok",false))return;
 auto arr=root.GetNamedArray(L"data");std::vector<Section> next;std::vector<Media> featured;
 for(auto const& v:arr){auto so=v.GetObject();Section sec;sec.title=field(so,L"title");sec.banner=boolean(so,L"isBanner");sec.ranked=boolean(so,L"ranked");
 auto list=so.GetNamedArray(L"items",JsonArray());for(auto const& iv:list){auto io=iv.GetObject();Media m;m.id=field(io,L"id");m.title=field(io,L"title");m.cover=field(io,L"cover");m.backdrop=field(io,L"backdrop");m.rating=field(io,L"rating");m.year=field(io,L"year");m.genre=field(io,L"genre");m.description=field(io,L"description");if(m.id.empty()||m.title.empty())continue;sec.items.push_back(m);}
 if(!sec.items.empty())next.push_back(sec);
 }
 for(auto const& s:next)if(s.banner||s.ranked||s.title.find(L"Trending")!=std::wstring::npos||s.title.find(L"Popular")!=std::wstring::npos)for(auto const& m:s.items)if(!m.backdrop.empty())featured.push_back(m);
 for(auto const& s:next)for(auto const& m:s.items)if(!m.backdrop.empty())featured.push_back(m);
 std::vector<Media> unique;for(auto const& m:featured)if(std::none_of(unique.begin(),unique.end(),[&](auto const& x){return x.id==m.id;}))unique.push_back(m);
 {std::lock_guard<std::mutex> l(gate);sections=std::move(next);heroes=std::move(unique);}
 // Prefetch the hero and first posters away from the UI thread.
 std::vector<std::wstring> urls;{std::lock_guard<std::mutex> l(gate);for(auto const& m:heroes){urls.push_back(m.cover.empty()?m.backdrop:m.cover);if(urls.size()>=10)break;}for(auto const& s:sections)for(auto const& m:s.items){urls.push_back(m.cover);if(urls.size()>=35)break;} }
 for(auto const& u:urls)fetchImage(u);
 }catch(...){}
}
void image(HDC dc,const std::wstring& path,RECT r,bool crop=true){
 if(path.empty())return;auto file=cacheRoot+L"\\images\\"+urlName(path);
 if(!std::filesystem::exists(file))return;Bitmap b(file.c_str());if(b.GetLastStatus()!=Ok)return;
 Graphics g(dc);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetSmoothingMode(SmoothingModeAntiAlias);
 float sw=(float)b.GetWidth(),sh=(float)b.GetHeight(),dw=(float)(r.right-r.left),dh=(float)(r.bottom-r.top);
 if(crop){float scale=std::max(dw/sw,dh/sh);float cw=dw/scale,ch=dh/scale;float sx=(sw-cw)/2,sy=(sh-ch)/2;g.DrawImage(&b,Rect(r.left,r.top,(INT)dw,(INT)dh),sx,sy,cw,ch,UnitPixel);}
 else g.DrawImage(&b,r.left,r.top,(INT)dw,(INT)dh);
}
void text(HDC d,int x,int y,const std::wstring& s,int size,COLORREF color,bool bold=false){HFONT f=CreateFontW(size,0,0,0,bold?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");auto old=SelectObject(d,f);SetBkMode(d,TRANSPARENT);SetTextColor(d,color);TextOutW(d,x,y,s.c_str(),(int)s.size());SelectObject(d,old);DeleteObject(f);}
}
namespace flixora_home {
void start(){if(loading)return;loading=true;cacheRoot=appDir();if(!gdipToken){GdiplusStartupInput i;GdiplusStartup(&gdipToken,&i,nullptr);}std::thread(load).detach();}
void draw(HDC dc,int l,int r,int bottom){
 std::vector<Section> ss;std::vector<Media> hs;{std::lock_guard<std::mutex> lock(gate);ss=sections;hs=heroes;}
 int w=r-l;{HBRUSH b=CreateSolidBrush(RGB(23,23,27));HPEN p=CreatePen(PS_SOLID,1,RGB(42,42,46));auto ob=SelectObject(dc,b);auto op=SelectObject(dc,p);RoundRect(dc,l+12,22,r-12,70,24,24);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p);}text(dc,l+32,37,L"⌕  Search movies, series, anime...",14,RGB(145,145,151));if(hs.empty()){text(dc,l+24,150,L"Loading your FLIXORA home...",18,RGB(190,190,190));return;}
 static size_t index=0;static ULONGLONG last=GetTickCount64();if(hs.size()>1&&GetTickCount64()-last>8000){index=(index+1)%hs.size();last=GetTickCount64();}
 auto h=hs[index%hs.size()];RECT hero{l,94,r,594};auto bg=h.cover.empty()?h.backdrop:h.cover;image(dc,bg,hero);
 Graphics g(dc);LinearGradientBrush shade(Point(0,hero.top+150),Point(0,hero.bottom),Color(0,0,0,0),Color(255,0,0,0));g.FillRectangle(&shade,hero.left,hero.top,hero.right-hero.left,hero.bottom-hero.top);
 int oldAlign=SetTextAlign(dc,TA_CENTER);int center=(l+r)/2;text(dc,center,hero.bottom-178,h.title,29,RGB(255,255,255),true);
 std::wstring meta=L"RELEASED";if(!h.rating.empty())meta+=L"   ★ "+h.rating;if(!h.year.empty())meta+=L"   |   "+h.year;if(!h.genre.empty())meta+=L"   |   "+h.genre;
 text(dc,center,hero.bottom-135,meta,14,RGB(250,225,166),true);
 text(dc,center,hero.bottom-104,h.description.substr(0,130),13,RGB(240,240,240));
 text(dc,center,hero.bottom-52,L"▶  Watch now       +  Saved       ⓘ  Details",14,RGB(255,255,255),true);SetTextAlign(dc,oldAlign);
 int y=620;for(auto const& s:ss){if(s.banner||s.items.empty())continue;if(y+240>bottom)break;text(dc,l+18,y,s.title,20,RGB(245,245,245),true);y+=34;int x=l+18;
 for(auto const& m:s.items){if(x+116>r-8)break;RECT p{x,y,x+104,y+156};image(dc,m.cover,p);if(!m.cover.empty()&&!std::filesystem::exists(cacheRoot+L"\\images\\"+urlName(m.cover))){std::thread([u=m.cover]{fetchImage(u);}).detach();}
 text(dc,x,y+160,m.title.substr(0,18),11,RGB(240,240,240));x+=116;}y+=202;}
}
}
