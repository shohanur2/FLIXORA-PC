#include <windows.h>
#include <windowsx.h>
#include <algorithm>

namespace {
constexpr wchar_t CLASS_NAME[] = L"FLIXORA_PC_WINDOW";
constexpr int SIDE = 238;
int width = 1280, height = 800, shimmer = 0, selected = 0;
HFONT brandFont = nullptr, navFont = nullptr, titleFont = nullptr;
const wchar_t* items[] = {L"Home",L"Browser",L"Saved",L"Downloads",L"Me"};
const COLORREF bg=RGB(8,8,10), panel=RGB(14,14,17), gold=RGB(224,177,74), muted=RGB(145,145,151);

void fill(HDC d, RECT r, COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);}
void txt(HDC d,int x,int y,const wchar_t*s,HFONT f,COLORREF c){SetBkMode(d,TRANSPARENT);SetTextColor(d,c);auto o=SelectObject(d,f);TextOutW(d,x,y,s,lstrlenW(s));SelectObject(d,o);}
void round(HDC d,RECT r,int rad,COLORREF c){HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_NULL,0,c);auto ob=SelectObject(d,b);auto op=SelectObject(d,p);RoundRect(d,r.left,r.top,r.right,r.bottom,rad,rad);SelectObject(d,ob);SelectObject(d,op);DeleteObject(b);DeleteObject(p);}
void brand(HDC d){
 RECT area{0,0,SIDE,94};fill(d,area,panel);
 RECT r{22,22,66,66};round(d,r,12,RGB(35,28,16));
 HPEN p=CreatePen(PS_SOLID,2,gold);auto op=SelectObject(d,p);auto ob=SelectObject(d,GetStockObject(HOLLOW_BRUSH));RoundRect(d,23,23,65,65,12,12);SelectObject(d,ob);SelectObject(d,op);DeleteObject(p);
 HFONT f=CreateFontW(31,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Arial");txt(d,32,28,L"F",f,gold);DeleteObject(f);
 txt(d,78,26,L"FLIXORA",brandFont,RGB(245,218,157));
 // Restrict the moving gold shimmer to the wordmark; the rest of the window is never invalidated.
 RECT word{78,24,210,54};HRGN clip=CreateRectRgn(word.left,word.top,word.right,word.bottom);SelectClipRgn(d,clip);
 TRIVERTEX v[2]={{static_cast<LONG>(78+(shimmer%132)),25,0xffff,0xffff,0xffff,0xffff},{static_cast<LONG>(88+(shimmer%132)),51,0xffff,0xd000,0x7000,0xffff}};
 GRADIENT_RECT gr{0,1};GradientFill(d,v,2,&gr,1,GRADIENT_FILL_RECT_H);SelectClipRgn(d,nullptr);DeleteObject(clip);
 txt(d,79,52,L"ENTERTAINMENT",navFont,muted);
}
void navigation(HDC d){
 for(int i=0;i<5;i++){int y=112+i*57;if(i==selected){RECT a{13,y-8,SIDE-13,y+38};round(d,a,10,RGB(39,32,20));RECT stripe{13,y-1,16,y+31};fill(d,stripe,gold);}
 // Text-only navigation: no icons, glyphs or decorative letters.
 txt(d,30,y+2,items[i],navFont,i==selected?RGB(247,220,166):RGB(190,190,194));}
 HPEN p=CreatePen(PS_SOLID,1,RGB(35,35,39));auto o=SelectObject(d,p);MoveToEx(d,18,height-68,nullptr);LineTo(d,SIDE-18,height-68);SelectObject(d,o);DeleteObject(p);
 txt(d,25,height-45,L"FLIXORA FOR WINDOWS",navFont,RGB(125,125,132));
}
void home(HDC d){
 int l=SIDE+34,r=width-34;txt(d,l,34,L"Welcome to FLIXORA",titleFont,RGB(245,245,247));txt(d,l,72,L"Your movies, series and more — all in one place.",navFont,muted);
 RECT hero{l,112,r,390};round(d,hero,18,RGB(25,22,18));RECT edge{l,112,r,114};fill(d,edge,RGB(123,91,39));
 txt(d,l+30,154,L"DISCOVER YOUR NEXT FAVORITE",navFont,gold);txt(d,l+30,200,L"Stories worth staying in for.",titleFont,RGB(250,246,235));txt(d,l+30,244,L"Your FLIXORA home is getting ready.",navFont,RGB(190,184,171));
 txt(d,l,430,L"Explore FLIXORA",titleFont,RGB(242,242,244));
 const wchar_t* labels[]={L"New Releases",L"Trending Now",L"Movies",L"Web Series"};int gap=14,cw=std::max(120,(r-l-3*gap)/4);
 for(int i=0;i<4;i++){int x=l+i*(cw+gap);RECT c{x,474,std::min(x+cw,r),590};round(d,c,12,RGB(22,22,26));txt(d,x+15,499,labels[i],navFont,RGB(225,208,172));txt(d,x+15,531,L"Coming soon",navFont,muted);}
}
void paint(HWND w){PAINTSTRUCT ps;HDC d=BeginPaint(w,&ps);RECT c;GetClientRect(w,&c);width=c.right;height=c.bottom;fill(d,c,bg);RECT s{0,0,SIDE,height};fill(d,s,panel);
 HPEN p=CreatePen(PS_SOLID,1,RGB(34,34,38));auto o=SelectObject(d,p);MoveToEx(d,SIDE-1,0,nullptr);LineTo(d,SIDE-1,height);SelectObject(d,o);DeleteObject(p);
 brand(d);navigation(d);if(selected==0)home(d);else{txt(d,SIDE+36,38,items[selected],titleFont,RGB(245,245,247));txt(d,SIDE+36,82,L"This section will be built step by step.",navFont,muted);}EndPaint(w,&ps);}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){switch(m){
 case WM_PAINT:paint(w);return 0;
 case WM_CREATE:brandFont=CreateFontW(25,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Arial");navFont=CreateFontW(15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");titleFont=CreateFontW(24,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");SetTimer(w,1,90,nullptr);return 0;
 case WM_TIMER:shimmer=(shimmer+4)%132;{RECT r{76,20,214,58};InvalidateRect(w,&r,FALSE);}return 0;
 case WM_SIZE:InvalidateRect(w,nullptr,TRUE);return 0;
 case WM_LBUTTONUP:{int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);if(x<SIDE&&y>=104&&y<389){selected=(y-104)/57;InvalidateRect(w,nullptr,FALSE);}return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_DESTROY:KillTimer(w,1);DeleteObject(brandFont);DeleteObject(navFont);DeleteObject(titleFont);PostQuitMessage(0);return 0;
 }return DefWindowProcW(w,m,a,b);}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){SetProcessDPIAware();WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=h;wc.lpszClassName=CLASS_NAME;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.style=CS_HREDRAW|CS_VREDRAW;if(!RegisterClassW(&wc))return 1;HWND w=CreateWindowExW(0,CLASS_NAME,L"FLIXORA",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,nullptr,nullptr,h,nullptr);if(!w)return 1;ShowWindow(w,show);UpdateWindow(w);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return (int)m.wParam;}
