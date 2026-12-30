"""Isolated OLED rasterizer regression: compile the real icon functions and font.

The rest of bitmaps.cc depends on the target SDK. Extract only its contiguous
icon implementation, and replace the LCD register interface with a page buffer.
No hardware timing claims.
"""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
gui = root / "src/application/gui"
bitmaps = (gui / "bitmaps/bitmaps.cc").read_text()
start = bitmaps.index("static void effect_icon_draw(")
end = bitmaps.index("\nvoid ", bitmaps.index("void effect_icon(", start) + 5)
renderer = bitmaps[start:end]
header = (gui / "bitmaps/bitmaps.h").read_text()
sizes = next(line for line in header.splitlines() if line.startswith("enum { EFFECT_ICON_STD_WIDTH"))
font = (gui / "fonts/SystemFont5x7.h").read_text()
font = font[font.index("const uint8_t SystemFont5x7[]"):font.index("uint32_t Arsys_sym(")]
test = r"""
int main()
{
    const char* names[] = {"GT","FX1","NAM","IR","FX2","RV"};
    const unsigned positions[] = {2,20,44,68,86,110};
    unsigned checks = 0;
    for (unsigned mode=0;mode<3;++mode) {
        memset(lcd,0xff,sizeof lcd);
        bytes=0;
        unsigned x=(128-(3*EFFECT_ICON_STD_WIDTH+3*EFFECT_ICON_BIG_WIDTH+
                           5*EFFECT_ICON_GAP))/2;
        for (unsigned j=0;j<6;++j) {
            unsigned w=names[j][2]?EFFECT_ICON_BIG_WIDTH:EFFECT_ICON_STD_WIDTH;
            assert(x==positions[j]);
            unsigned previous=bytes;
            effect_icon(x,0,(uint8_t*)names[j],mode);
            assert(bytes-previous==2*w);
            auto inside=[&](int a,int b) {
                return a>=0 && a<int(w) && b>=0 && b<11 &&
                    std::min(a,int(w)-1-a)+std::min(b,10-b)>=2;
            };
            for (int a=0;a<int(w);++a) for (int b=0;b<16;++b) {
                bool edge=inside(a,b) && (!inside(a-1,b)||!inside(a+1,b)||
                    !inside(a,b-1)||!inside(a,b+1));
                int c=a-2;
                bool letter=c>=0 && c<int(strlen(names[j])*6) && b>=2 && b<=8 &&
                    ((SystemFont5x7[(names[j][c/6]-32)*6+c%6]>>(b-2))&1);
                bool expected=inside(a,b)&&(mode==1?!letter:mode==2?edge:edge||letter);
                assert(bool((lcd[b/8][x+a]>>(b%8))&1)==expected);
                ++checks;
            }
            x+=w+EFFECT_ICON_GAP;
        }
        assert(x==128 && bytes==216);
        for (unsigned p=2;p<4;++p) for (unsigned a=0;a<128;++a)
            assert(lcd[p][a]==0xff);
    }
    printf("%u icon pixel checks PASS\n", checks);
}
"""
mock = r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <algorithm>
static uint8_t lcd[4][128];
static unsigned colNow, pageNow, bytes;
void LCD_SetColumnAddress(uint8_t col) {colNow=col;assert(col<128);}
void LCD_SetPageAddress(uint8_t pag) {pageNow=pag;assert(pag<4);}
void LCD_WriteData(uint32_t value) {lcd[pageNow][colNow]=value; ++bytes;}
"""
with tempfile.TemporaryDirectory() as d:
    src = Path(d) / "icons.cc"
    exe = Path(d) / "icons"
    src.write_text("\n".join((mock, sizes, font, renderer, test)))
    subprocess.run([os.environ.get("CXX","c++"), "-std=c++11", "-O2",
                    "-Wall", "-Wextra", "-Werror", "-pedantic",
                    "-fsanitize=undefined", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
