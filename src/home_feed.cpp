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
#include <atomic>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <unordered_map>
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
std::unordered_map<std::wstring,std::shared_ptr<Bitmap>> imageCache;
std::wstring cacheRoot;
ULONG_PTR gdipToken=0;
std::atomic<bool> stopping{false};
bool loading=false;
std::thread loader;
int scrollOffset=0;
ULONGLONG lastScrollAt=0;
std::vector<float> rowScroll,rowScrollTarget;
int dragRow=-1,dragStartX=0;
float dragStartOffset=0;
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);if(n<=1)return {};std::wstring o((size_t)n,L'\\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,o.data(),n);o.resize((size_t)n-1);return o;}
std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);if(n<=1)return {};std::string o((size_t)n,'\\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,o.data(),n,nullptr,nullptr);o.resize((size_t)n-1);return o;}
std::wstring field(JsonObject o,const wchar_t* k){try{auto value=o.GetNamedString(k,L"");return std::wstring(value.c_str());}catch(...){return {};}}
bool boolean(JsonObject o,const wchar_t* k){try{return o.GetNamedBoolean(k);}catch(...){return false;}}
std::wstring appDir(){PWSTR p=nullptr;HRESULT hr=SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p);std::wstring root=SUCCEEDED(hr)&&p?p:L".";if(p)CoTaskMemFree(p);return root+L"\\FLIXORA";}
std::wstring urlName(const std::wstring& u){return std::to_wstring(std::hash<std::wstring>{}(u))+L".img";}
std::wstring fetchImage(const std::wstring& url){
 if(stopping||url.empty()||(url.find(L"https://")!=0&&url.find(L"http://")!=0))return {};
 try{
  auto dir=cacheRoot+L"\\images";std::filesystem::create_directories(dir);
  auto path=dir+L"\\"+urlName(url);if(std::filesystem::exists(path)&&std::filesystem::file_size(path)>0)return path;
  URL_COMPONENTS c{};c.dwStructSize=sizeof(c);c.dwSchemeLength=c.dwHostNameLength=c.dwUrlPathLength=c.dwExtraInfoLength=(DWORD)-1;
  if(!WinHttpCrackUrl(url.c_str(),0,0,&c))return {};
  std::wstring host(c.lpszHostName,c.dwHostNameLength),resource(c.lpszUrlPath,c.dwUrlPathLength);
  if(c.dwExtraInfoLength)resource.append(c.lpszExtraInfo,c.dwExtraInfoLength);
  HINTERNET s=WinHttpOpen(L"FLIXORA/Windows",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
  if(!s)return {};WinHttpSetTimeouts(s,3000,3000,5000,5000);
  HINTERNET conn=WinHttpConnect(s,host.c_str(),c.nPort,0);
  HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",resource.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,c.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):nullptr;
  std::vector<char> bytes;
  if(req&&WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(req,nullptr)){
   DWORD avail=0;do{if(stopping)break;avail=0;if(!WinHttpQueryDataAvailable(req,&avail)||!avail)break;if(bytes.size()+avail>12*1024*1024)break;size_t old=bytes.size();bytes.resize(old+avail);DWORD got=0;if(!WinHttpReadData(req,bytes.data()+old,avail,&got)){bytes.resize(old);break;}bytes.resize(old+got);}while(avail);
  }
  if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);WinHttpCloseHandle(s);
  if(bytes.empty()||stopping)return {};
  auto tmp=path+L".tmp";{std::ofstream f(tmp,std::ios::binary);if(!f)return {};f.write(bytes.data(),(std::streamsize)bytes.size());if(!f)return {};}
  std::error_code ec;std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return {};}return path;
 }catch(...){return {};}
}
bool publishFeed(const std::string& json){
 try{
  auto root=JsonObject::Parse(winrt::to_hstring(json));if(!root.GetNamedBoolean(L"ok",false))return false;
  auto arr=root.GetNamedArray(L"data");std::vector<Section> next;std::vector<Media> featured;
  for(auto const& v:arr){
   if(stopping)return false;auto so=v.GetObject();Section sec;sec.title=field(so,L"title");sec.banner=boolean(so,L"isBanner");sec.ranked=boolean(so,L"ranked");
   auto list=so.GetNamedArray(L"items",JsonArray());
   for(auto const& iv:list){auto io=iv.GetObject();Media m;m.id=field(io,L"id");m.title=field(io,L"title");m.cover=field(io,L"cover");m.backdrop=field(io,L"backdrop");m.rating=field(io,L"rating");m.year=field(io,L"year");m.genre=field(io,L"genre");m.description=field(io,L"description");if(m.id.empty()||m.title.empty())continue;sec.items.push_back(std::move(m));}
   if(!sec.items.empty())next.push_back(std::move(sec));
  }
  for(auto const& s:next)for(auto const& m:s.items)if(!m.backdrop.empty()&&(s.banner||s.ranked||s.title.find(L"Trending")!=std::wstring::npos||s.title.find(L"Popular")!=std::wstring::npos))featured.push_back(m);
  if(featured.empty())for(auto const& s:next)for(auto const& m:s.items)if(!m.backdrop.empty())featured.push_back(m);
  std::vector<Media> unique;for(auto const& m:featured)if(std::none_of(unique.begin(),unique.end(),[&](auto const& x){return x.id==m.id;}))unique.push_back(m);
  {std::lock_guard<std::mutex> l(gate);sections=std::move(next);heroes=std::move(unique);}
  return true;
 }catch(...){return false;}
}
void preloadImages(){
 try{
  std::vector<std::wstring> urls;{std::lock_guard<std::mutex> l(gate);for(auto const& m:heroes){urls.push_back(m.cover.empty()?m.backdrop:m.cover);if(urls.size()>=8)break;}for(auto const& s:sections){for(auto const& m:s.items){if(!m.cover.empty())urls.push_back(m.cover);if(urls.size()>=40)break;}if(urls.size()>=40)break;}}
  std::vector<std::wstring> uniqueUrls;for(auto const& u:urls)if(!u.empty()&&std::find(uniqueUrls.begin(),uniqueUrls.end(),u)==uniqueUrls.end())uniqueUrls.push_back(u);
  std::atomic<size_t> nextImage{0};std::vector<std::thread> imageWorkers;const size_t workerCount=std::min<size_t>(4,uniqueUrls.size());
  for(size_t n=0;n<workerCount;++n)imageWorkers.emplace_back([&]{for(;;){size_t i=nextImage.fetch_add(1);if(i>=uniqueUrls.size()||stopping)break;fetchImage(uniqueUrls[i]);}});
  for(auto& worker:imageWorkers)if(worker.joinable())worker.join();
 }catch(...){}
}
void load(){
 try{
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  std::filesystem::create_directories(cacheRoot+L"\\images");
  auto feed=cacheRoot+L"\\home.json";
  // Paint the last successful feed immediately; refresh it from the API afterward.
  try{std::ifstream cached(feed,std::ios::binary);if(cached){std::string saved((std::istreambuf_iterator<char>(cached)),std::istreambuf_iterator<char>());if(!saved.empty())publishFeed(saved);}}catch(...){}
  if(stopping)return;
  HMODULE dll=LoadLibraryW(L"sparkbox_ffi.dll");if(!dll)return;
  using Home=char*(*)();using Free=void(*)(char*);
  auto home=(Home)GetProcAddress(dll,"sparkbox_home");auto release=(Free)GetProcAddress(dll,"sparkbox_free_string");
  if(!home||!release){FreeLibrary(dll);return;}
  char* raw=home();if(!raw){FreeLibrary(dll);return;}
  std::string json(raw);release(raw);FreeLibrary(dll);
  if(stopping)return;
  if(publishFeed(json)){std::ofstream out(feed,std::ios::binary|std::ios::trunc);if(out)out<<json;out.close();preloadImages();}
 }catch(...){}
}
void image(HDC dc,const std::wstring& url,RECT r,bool crop=true,float opacity=1.0f){
 if(url.empty())return;
 try{auto file=cacheRoot+L"\\images\\"+urlName(url);if(!std::filesystem::exists(file))return;auto it=imageCache.find(url);if(it==imageCache.end()){auto loaded=std::make_shared<Bitmap>(file.c_str());if(loaded->GetLastStatus()!=Ok)return;it=imageCache.emplace(url,std::move(loaded)).first;}Bitmap* b=it->second.get();
  Graphics g(dc);g.SetInterpolationMode(InterpolationModeBilinear);
  float sw=(float)b->GetWidth(),sh=(float)b->GetHeight(),dw=(float)(r.right-r.left),dh=(float)(r.bottom-r.top);if(sw<=0||sh<=0||dw<=0||dh<=0)return;
  ImageAttributes attributes;ColorMatrix matrix{};matrix.m[0][0]=matrix.m[1][1]=matrix.m[2][2]=matrix.m[3][3]=1.0f;matrix.m[4][4]=1.0f;matrix.m[3][3]=std::clamp(opacity,0.0f,1.0f);attributes.SetColorMatrix(&matrix,ColorMatrixFlagsDefault,ColorAdjustTypeBitmap);
  if(crop){float scale=std::max(dw/sw,dh/sh);float cw=dw/scale,ch=dh/scale;float sx=(sw-cw)/2,sy=(sh-ch)/2;g.DrawImage(b,RectF((REAL)r.left,(REAL)r.top,(REAL)dw,(REAL)dh),sx,sy,cw,ch,UnitPixel,&attributes);}else g.DrawImage(b,RectF((REAL)r.left,(REAL)r.top,(REAL)dw,(REAL)dh),0.0f,0.0f,sw,sh,UnitPixel,&attributes);
 }catch(...){}
}
void text(HDC d,int x,int y,const std::wstring& s,int size,COLORREF color,bool bold=false){static std::unordered_map<unsigned,HFONT> fonts;unsigned key=(unsigned)(size*2+(bold?1:0));auto it=fonts.find(key);if(it==fonts.end())it=fonts.emplace(key,CreateFontW(size,0,0,0,bold?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI")).first;auto old=SelectObject(d,it->second);SetBkMode(d,TRANSPARENT);SetTextColor(d,color);TextOutW(d,x,y,s.c_str(),(int)s.size());SelectObject(d,old);}
}
namespace flixora_home {
void start(){if(loading)return;loading=true;stopping=false;cacheRoot=appDir();if(!gdipToken){GdiplusStartupInput i;GdiplusStartup(&gdipToken,&i,nullptr);}loader=std::thread(load);}
void stop(){stopping=true;if(loader.joinable())loader.join();imageCache.clear();if(gdipToken){GdiplusShutdown(gdipToken);gdipToken=0;}}
void scroll(int delta){scrollOffset=std::max(0,scrollOffset-delta/3);lastScrollAt=GetTickCount64();}
bool pointerDown(int x,int y,int l,int r){
 std::vector<Section> ss;{std::lock_guard<std::mutex> lock(gate);ss=sections;}
 int rowY=492-scrollOffset;int row=0;const int rowLeft=l+18,rowRight=r-8;
 for(auto const& sec:ss){if(sec.banner||sec.items.empty())continue;
  int top=rowY+39;
  if(y>=rowY&&y<=top+180&&x>=rowLeft&&x<=rowRight){
   if(rowScrollTarget.size()<=row)rowScrollTarget.resize(row+1,0.0f);
   dragRow=(int)row;dragStartX=x;dragStartOffset=rowScrollTarget[row];return true;
  }
  rowY+=39+156+24+24;row++;
 }
 return false;
}
void pointerMove(int x){if(dragRow>=0&&(size_t)dragRow<rowScrollTarget.size())rowScrollTarget[dragRow]=std::max(0.0f,dragStartOffset+(float)(dragStartX-x));}
bool pointerUp(){bool was=dragRow>=0;dragRow=-1;return was;}
void draw(HDC dc,int l,int r,int bottom){
 std::vector<Section> ss;std::vector<Media> hs;{std::lock_guard<std::mutex> lock(gate);ss=sections;hs=heroes;}
 int w=r-l;
 {HBRUSH b=CreateSolidBrush(RGB(23,23,27));HPEN p=CreatePen(PS_SOLID,1,RGB(42,42,46));auto ob=SelectObject(dc,b);auto op=SelectObject(dc,p);RoundRect(dc,l+12,22,r-12,70,24,24);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p);}
 text(dc,l+32,37,L"⌕  Search movies, series, anime...",14,RGB(145,145,151));
 if(hs.empty()){text(dc,l+24,145,L"Loading your FLIXORA home...",18,RGB(190,190,190));if(!ss.empty()){}return;}
 static size_t index=0;static ULONGLONG lastSwitch=0,transitionStart=0,zoomStart=0;static bool wasScrolling=false;
 ULONGLONG now=GetTickCount64();bool scrolling=lastScrollAt&&now-lastScrollAt<700;
 if(!lastSwitch){lastSwitch=now;zoomStart=now+1000;}
 if(scrolling){wasScrolling=true;zoomStart=now+1000;lastSwitch=now;}
 else if(wasScrolling){wasScrolling=false;lastSwitch=now;zoomStart=now+1000;}
 if(hs.size()>1&&!scrolling&&!transitionStart&&now-lastSwitch>=8000)transitionStart=now;
 size_t next=(index+1)%hs.size();RECT hero{l,94,r,470};int heroW=hero.right-hero.left;
 float zoom=1.0f;if(!scrolling&&zoomStart&&now>zoomStart)zoom=1.0f+0.08f*std::clamp((float)(now-zoomStart)/7000.0f,0.0f,1.0f);
 int savedHero=SaveDC(dc);IntersectClipRect(dc,hero.left,hero.top,hero.right,hero.bottom);
 auto heroUrl=[](const Media& m)->const std::wstring&{return m.cover.empty()?m.backdrop:m.cover;};
 auto zoomRect=[&](RECT base,float z){int extraX=(int)((base.right-base.left)*(z-1.0f)*0.5f);int extraY=(int)((base.bottom-base.top)*(z-1.0f)*0.5f);base.left-=extraX;base.right+=extraX;base.top-=extraY;base.bottom+=extraY;return base;};
 if(transitionStart&&hs.size()>1){
  float p=std::clamp((float)(now-transitionStart)/650.0f,0.0f,1.0f);float fade=std::clamp((float)(now-transitionStart)/450.0f,0.0f,1.0f);int shift=(int)(heroW*p);
  RECT outgoing=zoomRect(hero,zoom),incoming=zoomRect(hero,zoom);outgoing.left-=shift;outgoing.right-=shift;incoming.left+=heroW-shift;incoming.right+=heroW-shift;
  image(dc,heroUrl(hs[index]),outgoing,true,1.0f-fade);image(dc,heroUrl(hs[next]),incoming,true,fade);
  if(p>=1.0f){index=next;transitionStart=0;lastSwitch=now;zoomStart=now+1000;}
 }else image(dc,heroUrl(hs[index]),zoomRect(hero,zoom));
 RestoreDC(dc,savedHero);
 Graphics shadeGraphics(dc);LinearGradientBrush shade(Point(0,hero.top+30),Point(0,hero.bottom),Color(0,0,0,0),Color(255,0,0,0));shadeGraphics.FillRectangle(&shade,hero.left,hero.top,hero.right-hero.left,hero.bottom-hero.top);
 const auto& h=hs[index];int oldAlign=SetTextAlign(dc,TA_CENTER);int center=(l+r)/2;
 text(dc,center,hero.bottom-142,h.title,27,RGB(255,255,255),true);
 std::wstring meta=L"RELEASED";if(!h.rating.empty())meta+=L"   ★ "+h.rating;if(!h.year.empty())meta+=L"   |   "+h.year;if(!h.genre.empty())meta+=L"   |   "+h.genre;
 text(dc,center,hero.bottom-108,meta,13,RGB(250,225,166),true);
 text(dc,center,hero.bottom-80,h.description.substr(0,115),12,RGB(240,240,240));
 text(dc,center,hero.bottom-39,L"▶  Watch now       +  Saved       ⓘ  Details",13,RGB(255,255,255),true);
 std::wstring dots;for(size_t i=0;i<std::min<size_t>(hs.size(),7);++i)dots+=(i==index?L"●  ":L"○  ");text(dc,center,hero.bottom-15,dots,9,RGB(245,210,130));SetTextAlign(dc,oldAlign);
 int y=492-scrollOffset;int visibleTop=470,visibleBottom=bottom;int saved=SaveDC(dc);IntersectClipRect(dc,l,visibleTop,r,visibleBottom);
 size_t row=0;const int rowLeft=l+18,rowRight=r-8,posterW=104,posterH=156,gap=10,step=posterW+gap;
 for(auto const& sec:ss){if(sec.banner||sec.items.empty())continue;
  if(rowScroll.size()<=row){rowScroll.resize(row+1,0.0f);rowScrollTarget.resize(row+1,0.0f);}
  text(dc,l+18,y,sec.title,19,RGB(245,245,245),true);
  float maxOffset=std::max(0.0f,(float)(sec.items.size()*step-gap-(rowRight-rowLeft)));
  rowScrollTarget[row]=std::clamp(rowScrollTarget[row],0.0f,maxOffset);
  rowScroll[row]+=(rowScrollTarget[row]-rowScroll[row])*0.28f;
  if(std::abs(rowScrollTarget[row]-rowScroll[row])<0.5f)rowScroll[row]=rowScrollTarget[row];
  int posterTop=y+39;int rowClip=SaveDC(dc);IntersectClipRect(dc,rowLeft,posterTop-3,rowRight,posterTop+posterH+31);
  if(y+39+posterH+24<visibleTop||y>visibleBottom){y+=39+posterH+24+24;row++;continue;}
   const double scrollPx=static_cast<double>(rowScroll[row]);
   const double stepPx=static_cast<double>(step);
   const size_t first=static_cast<size_t>(std::min(static_cast<double>(sec.items.size()),std::max(0.0,std::floor((scrollPx-static_cast<double>(posterW))/stepPx))));
   const size_t last=static_cast<size_t>(std::min(static_cast<double>(sec.items.size()),std::ceil((scrollPx+static_cast<double>(rowRight-rowLeft+posterW))/stepPx)));
  static HFONT posterFont=CreateFontW(11,0,0,0,FW_MEDIUM,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");HGDIOBJ oldPosterFont=SelectObject(dc,posterFont);
  for(size_t i=first;i<last;++i){
   const auto& m=sec.items[i];float center=(float)rowLeft+(float)i*step-rowScroll[row]+posterW*0.5f;
   float viewportCenter=(rowLeft+rowRight)*0.5f,halfViewport=std::max(1.0f,(rowRight-rowLeft)*0.5f);
   float distance=std::clamp((center-viewportCenter)/halfViewport,-1.0f,1.0f);
   float scale=1.0f-std::abs(distance)*0.055f;
   float perspective=std::cos(std::abs(distance)*0.1745329f);
   int cardW=std::max(1,(int)(posterW*scale*perspective)),cardH=std::max(1,(int)(posterH*scale));
   int cardX=(int)(center-cardW*0.5f),cardY=posterTop+(posterH-cardH)/2;
   RECT card{cardX,cardY,cardX+cardW,cardY+cardH};
   HBRUSH back=CreateSolidBrush(RGB(28,28,32));FillRect(dc,&card,back);DeleteObject(back);
   image(dc,m.cover,card,true);
   RECT label{cardX,cardY+cardH,cardX+cardW,cardY+cardH+24};
   HBRUSH labelBrush=CreateSolidBrush(RGB(41,41,45));FillRect(dc,&label,labelBrush);DeleteObject(labelBrush);
   SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(245,245,247));
   RECT titleRect{label.left+5,label.top+2,label.right-5,label.bottom-2};
   DrawTextW(dc,m.title.c_str(),(int)m.title.size(),&titleRect,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_END_ELLIPSIS);
  }
  SelectObject(dc,oldPosterFont);RestoreDC(dc,rowClip);
  y+=39+posterH+24+24;row++;
 }
 RestoreDC(dc,saved);
}
}
