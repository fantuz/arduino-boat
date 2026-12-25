#pragma once
#include "Arduino.h"
constexpr int CTE32HR = 21, LANDSCAPE = 1;
inline uint8_t BigFont[1];
namespace model {
inline int started = 0, paints = 0;
inline std::string rows[9];
}
class UTFT {
 public:
  UTFT(int type, int rs, int wr, int cs, int reset) {
    assert(type == CTE32HR && rs == Pins05::lcdRS && wr == Pins05::lcdWR &&
           cs == Pins05::lcdCS && reset == Pins05::lcdReset);
    ++model::started;
  }
  void InitLCD(int orientation) { assert(orientation == LANDSCAPE); }
  void clrScr() { for (auto &r : model::rows) r.assign(28, ' '); }
  void setFont(uint8_t *font) { assert(font == BigFont); }
  void setColor(int, int, int) {}
  void setBackColor(int, int, int) {}
  void drawLine(int, int, int, int) {}
  void print(char *s, int x, int y) {
    assert(model::driver == LOW);
    assert(x >= 16 && (x-16)%16 == 0 && x+16*strlen(s) <= 464 && strlen(s) <= 4);
    int row = y == 12 ? 0 : y == 291 ? 8 : 1+(y-52)/34;
    assert(row >= 0 && row <= 8);
    model::rows[row].replace((x-16)/16, strlen(s), s);
    ++model::paints;
  }
};
