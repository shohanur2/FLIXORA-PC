#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <algorithm>
#include <string>
#include <gdiplus.h>
#include "home_feed.h"

namespace {
constexpr wchar_t CLASS_NAME[] = L"FLIXORA_PC_WINDOW";
constexpr int SIDE = 238;
int width = 1280, height = 800, shimmer = 0, selected = 0;
HFONT brandFont = nullptr, navFont = nullptr, titleFont = nullptr;
Gdiplus::PrivateFontCollection brandFontCollection;
Gdiplus::FontFamily* brandFontFamily = nullptr;
const wchar_t* items[] = {L"Home",L"Browser",L"Saved",L"Downloads",L"Me"};
const COLORREF bg=RGB(8,8,10), panel=RGB(14,14,17), gold=RGB(224,177,74), muted=RGB(145,145,151);
void fill(HDC d, RECT r, COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);}
void txt(HDC d,int x,int y,const wchar_t*s,HFONT f,COLORREF c){SetBkMode(d,TRANSPARENT);SetTextColor(d,c);auto o=SelectObject(d,f);TextOutW(d,x,y,s,lstrlenW(s));SelectObject(d,o);}
void round(HDC d,RECT r,int rad,COLORREF c){HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_NULL,0,c);auto ob=SelectObject(d,b);auto op=SelectObject(d,p);RoundRect(d,r.left,r.top,r.right,r.bottom,rad,rad);SelectObject(d,ob);SelectObject(d,op);DeleteObject(b);DeleteObject(p);}
void brand(HDC d){
 RECT area{0,0,SIDE,94};fill(d,area,panel);RECT r{22,22,66,66};round(d,r,12,RGB(35,28,16));
 HPEN p=CreatePen(PS_SOLID,2,gold);auto op=SelectObject(d,p);auto ob=SelectObject(d,GetStockObject(HOLLOW_BRUSH));RoundRect(d,23,23,65,65,12,12);SelectObject(d,ob);SelectObject(d,op);DeleteObject(p);
 HFONT f=CreateFontW(31,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Arial");txt(d,32,28,L"F",f,gold);DeleteObject(f);
 if(!brandFontFamily)return;
 Gdiplus::Graphics logo(d);logo.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
 Gdiplus::GraphicsPath word;
 word.AddString(L"FLIXORA",-1,brandFontFamily,Gdiplus::FontStyleRegular,29,Gdiplus::PointF(78,20),nullptr);
 const Gdiplus::REAL phase=(Gdiplus::REAL)(GetTickCount64()%2400)/2400.0f;
 const Gdiplus::REAL startX=-220.0f+440.0f*phase;
 Gdiplus::LinearGradientBrush shine(Gdiplus::PointF(startX,20),Gdiplus::PointF(startX+170.0f,52),Gdiplus::Color(255,140,100,23),Gdiplus::Color(255,140,100,23));
 Gdiplus::Color shineColors[5]={Gdiplus::Color(255,140,100,23),Gdiplus::Color(255,255,215,106),Gdiplus::Color(255,255,246,213),Gdiplus::Color(255,255,215,106),Gdiplus::Color(255,140,100,23)};
 Gdiplus::REAL shinePositions[5]={0.0f,0.25f,0.5f,0.75f,1.0f};
 Gdiplus::ColorBlend blend;blend.Colors=shineColors;blend.Positions=shinePositions;blend.Count=5;shine.SetInterpolationColors(&blend);
 logo.FillPath(&shine,&word);
 txt(d,79,52,L"ENTERTAINMENT",navFont,muted);
}
void navigation(HDC d){
 for(int i=0;i<5;i++){int y=112+i*57;if(i==selected){RECT a{13,y-8,SIDE-13,y+38};round(d,a,10,RGB(39,32,20));RECT stripe{13,y-1,16,y+31};fill(d,stripe,gold);}txt(d,30,y+2,items[i],navFont,i==selected?RGB(247,220,166):RGB(190,190,194));}
 HPEN p=CreatePen(PS_SOLID,1,RGB(35,35,39));auto o=SelectObject(d,p);MoveToEx(d,18,height-68,nullptr);LineTo(d,SIDE-18,height-68);SelectObject(d,o);DeleteObject(p);txt(d,25,height-45,L"FLIXORA FOR WINDOWS",navFont,RGB(125,125,132));
}
void home(HDC d){ flixora_home::draw(d,SIDE+34,width-34,height); }
void paint(HWND w){
 PAINTSTRUCT ps;HDC target=BeginPaint(w,&ps);RECT c;GetClientRect(w,&c);width=c.right;height=c.bottom;
 HDC d=CreateCompatibleDC(target);HBITMAP bitmap=CreateCompatibleBitmap(target,std::max(1,width),std::max(1,height));HGDIOBJ oldBitmap=SelectObject(d,bitmap);
 fill(d,c,bg);RECT s{0,0,SIDE,height};fill(d,s,panel);
 HPEN p=CreatePen(PS_SOLID,1,RGB(34,34,38));auto o=SelectObject(d,p);MoveToEx(d,SIDE-1,0,nullptr);LineTo(d,SIDE-1,height);SelectObject(d,o);DeleteObject(p);
 brand(d);navigation(d);if(selected==0)home(d);else{txt(d,SIDE+36,38,items[selected],titleFont,RGB(245,245,247));txt(d,SIDE+36,82,L"This section will be built step by step.",navFont,muted);}
 BitBlt(target,0,0,width,height,d,0,0,SRCCOPY);SelectObject(d,oldBitmap);DeleteObject(bitmap);DeleteDC(d);EndPaint(w,&ps);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){switch(m){
 case WM_PAINT:paint(w);return 0;
 case WM_CREATE:{
  wchar_t exe[MAX_PATH]{};GetModuleFileNameW(nullptr,exe,MAX_PATH);std::wstring fontPath(exe);auto slash=fontPath.find_last_of(L"\\\\/");fontPath=fontPath.substr(0,slash+1)+L"black_ops_one_regular.ttf";
  if(brandFontCollection.AddFontFile(fontPath.c_str())==Gdiplus::Ok){brandFontFamily=new Gdiplus::FontFamily();if(brandFontCollection.GetFamily(0,brandFontFamily)!=Gdiplus::Ok){delete brandFontFamily;brandFontFamily=nullptr;}}
  flixora_home::start();SetTimer(w,2,40,nullptr);brandFont=CreateFontW(25,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Arial");navFont=CreateFontW(15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");titleFont=CreateFontW(24,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");SetTimer(w,1,40,nullptr);return 0;}
 case WM_TIMER:if(a==1){shimmer=(shimmer+3)%132;RECT r{76,20,214,58};InvalidateRect(w,&r,FALSE);}else if(a==2){RECT content{SIDE,0,width,height};InvalidateRect(w,&content,FALSE);}return 0;
 case WM_MOUSEWHEEL:if(selected==0){flixora_home::scroll(GET_WHEEL_DELTA_WPARAM(a));InvalidateRect(w,nullptr,FALSE);}return 0;
 case WM_LBUTTONDOWN:{int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);if(selected==0&&x>=SIDE+34&&flixora_home::pointerDown(x,y,SIDE+34,width-34)){SetCapture(w);return 0;}return 0;}
 case WM_MOUSEMOVE:if(GetCapture()==w){flixora_home::pointerMove(GET_X_LPARAM(b));InvalidateRect(w,nullptr,FALSE);return 0;}return 0;
 case WM_SIZE:InvalidateRect(w,nullptr,TRUE);return 0;
 case WM_LBUTTONUP:{int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);if(GetCapture()==w){flixora_home::pointerUp();ReleaseCapture();InvalidateRect(w,nullptr,FALSE);return 0;}if(x<SIDE&&y>=104&&y<389){selected=(y-104)/57;InvalidateRect(w,nullptr,FALSE);}return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_DESTROY:KillTimer(w,1);KillTimer(w,2);flixora_home::stop();if(brandFontFamily){delete brandFontFamily;brandFontFamily=nullptr;}DeleteObject(brandFont);DeleteObject(navFont);DeleteObject(titleFont);PostQuitMessage(0);return 0;
 }return DefWindowProcW(w,m,a,b);}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){SetProcessDPIAware();WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=h;wc.lpszClassName=CLASS_NAME;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.style=CS_HREDRAW|CS_VREDRAW;if(!RegisterClassW(&wc))return 1;HWND w=CreateWindowExW(0,CLASS_NAME,L"FLIXORA",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,nullptr,nullptr,h,nullptr);if(!w)return 1;ShowWindow(w,show);UpdateWindow(w);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return (int)m.wParam;}
