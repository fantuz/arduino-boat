#pragma once
#include "Arduino.h"

extern "C" PC_IMPORT("print") void lcdPrint(const char *, int x, int y, int color);
extern "C" PC_IMPORT("rect") void lcdRect(int x, int y, int w, int h, int color);

constexpr int CTE32HR = 21, LANDSCAPE = 1;
inline uint8_t BigFont[1];

class UTFT {
  int color = 0;
 public:
  UTFT(int, int, int, int, int) {}
  void InitLCD(int) {}
  void clrScr() { lcdRect(0, 0, 480, 320, 0); }
  void setFont(uint8_t *) {}
  void setBackColor(int, int, int) {}
  void setColor(int r, int g, int b) { color = (r << 16) | (g << 8) | b; }
  void drawLine(int x, int y, int x2, int y2) {
    // Panel.h uses horizontal rules only. UTFT includes both endpoints.
    lcdRect(x, y, x2-x+1, y2-y+1, color);
  }
  void print(char *s, int x, int y) { lcdPrint(s, x, y, color); }
};
