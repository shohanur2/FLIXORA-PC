#pragma once
#include <windows.h>
namespace flixora_home {
void start();
void stop();
void scroll(int delta);
bool pointerDown(int x, int y, int left, int right);
void pointerMove(int x);
bool pointerUp();
void draw(HDC dc, int left, int right, int bottom);
}
