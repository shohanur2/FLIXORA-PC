#pragma once
#include <windows.h>
namespace flixora_home {
void start();
void stop();
void scroll(int delta);
void draw(HDC dc, int left, int right, int bottom);
}
