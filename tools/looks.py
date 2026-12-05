"""looks.py -- each feed's masthead and row colours, for tools/mkmast.py.

Colours are the brands' own (assets/logos/SOURCES-*.md says where each came
from); mkmast.py picks the nearest Atari colour unless `atari` overrides it.

Each look:
  logo     file in assets/logos
  bg       the masthead's background
  colors   up to 3 colours the logo is drawn in (each pixel takes the
           nearest of bg + these)
  height   the logo's height in scanlines, at most (it also has to fit
           MAX_W wide)
  align    "center" (default) or "left"
  crop     (from, to): the part of the logo's width to keep, as fractions
           (an icon whose own wordmark is too small at 160 pixels)
  text     words drawn after the logo: (string, font, colour)
  border   a frame round the logo, in this colour (HN's Y box)
  rules    bands under the masthead: [(colour, lines), ...], 2 lines at
           least: a DLI on each of two lines in a row nests, and the first
           then overwrites the second's colours
  card     the rows' colours: bg, title, who (author or time), body, cursor
  atari    {hex: Atari colour} where the nearest match isn't right
  tms      {hex: TMS9918 colour}, the same for the Adam (tools/tmsmast.py)
  tms_card {field: TMS9918 colour}: a card colour of the Adam's, where one
           hex is two fields that the TMS can't both show
  a2       {hex: "black" | "white" | "violet" | "green" | "blue" | "orange"}:
           the Apple II's HGR colour, where the nearest isn't right
           (tools/a2mast.py)
  a2_card  {"title" | "who" | "cursor": hue name}: the Apple II's headline,
           byline or cursor hue, where a2mast's choice isn't right
"""

VERDANA_B = "/usr/share/fonts/TTF/Verdanab.TTF"
DEJAVU_B = "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"

# On a real NTSC set, and in MAME: hue 1 yellow, 2 orange, 3 red-orange,
# 4 red, 5-6 purple, 7-8 blue, 9-A light blue and cyan, B-C green.
# atari800's palette (the preview's) is paler and makes oranges brown.

WHITE = "#FFFFFF"
BLACK = "#000000"


def light(title, who, cursor, body="#555555", bg=WHITE):
    return dict(bg=bg, title=title, who=who, body=body, cursor=cursor)


def dark(bg, who, cursor, title=WHITE, body="#B0B0B0"):
    return dict(bg=bg, title=title, who=who, body=body, cursor=cursor)


LOOKS = {
    "bbc": dict(logo="bbc.svg", bg="#B80000", colors=[WHITE], height=26,
                card=light(BLACK, "#B80000", "#B80000", body="#404040"),
                atari={"#B80000": 0x44}),
    "techcrunch": dict(logo="techcrunch.svg", bg="#212623", colors=[WHITE], height=22,
                       rules=[("#0AA43E", 2)],
                       card=dark("#212623", "#0AA43E", "#0AA43E"),
                       atari={"#0AA43E": 0xC8}),
    "reuters": dict(logo="reuters.svg", bg=WHITE, colors=["#D64000", "#212223"], height=26,
                    rules=[("#D64000", 2)],
                    card=light("#212223", "#D64000", "#D64000"),
                    atari={"#D64000": 0x36},
                    cga=dict(bg=15, pal=0, hi=0)),
    "kottke": dict(logo="kottke.png", bg=WHITE, colors=["#E8508A", "#F4C95D", "#222222"],
                   height=28, text=("kottke.org", VERDANA_B, "#222222"),
                   rules=[("#CC0000", 2)],
                   card=light(BLACK, "#CC0000", "#CC0000"),
                   atari={"#CC0000": 0x44, "#E8508A": 0x48, "#F4C95D": 0x1C}),
    "nyt": dict(logo="nyt.svg", bg=WHITE, colors=[BLACK], height=30,
                rules=[(BLACK, 2)],
                card=light(BLACK, "#326891", BLACK, body="#5A5A5A"),
                atari={"#326891": 0x94},
                cga=dict(bg=0, pal=1, hi=1)),
    "wired": dict(logo="wired.svg", bg=WHITE, colors=[BLACK], height=26,
                  rules=[(BLACK, 2)],
                  card=light(BLACK, "#EB0000", "#EB0000"),
                  atari={"#EB0000": 0x44}),
    "ft": dict(logo="ft.svg", bg="#FFF1E5", colors=["#33302E"], height=24,
               rules=[("#990F3D", 2)],
               card=light("#33302E", "#990F3D", "#990F3D", body="#66605C", bg="#FFF1E5"),
               atari={"#FFF1E5": 0x3E, "#990F3D": 0x44},
               a2={"#990F3D": "violet"}, a2_card={"who": "blue"},
               cga=dict(bg=15, pal=1, hi=0), cga_card={"body": 2}),
    "xkcd": dict(logo="xkcd.png", bg=WHITE, colors=["#6E7B91", BLACK], height=30,
                 rules=[("#6E7B91", 2)],
                 card=light(BLACK, "#4E5B71", "#6E7B91", body="#333333"),
                 atari={"#6E7B91": 0x96, "#4E5B71": 0x94},
                 a2={"#6E7B91": "black"},
                 cga=dict(bg=8, pal=1, hi=1)),
    "guardian": dict(logo="guardian.svg", bg="#052962", colors=[WHITE], height=32,
                     rules=[("#FFE500", 2)],
                     card=dark("#052962", "#FFE500", "#FFE500", body="#C1D8FC"),
                     atari={"#FFE500": 0x1E, "#C1D8FC": 0x9C},
                     a2={"#052962": "black"},
                     cga=dict(bg=1, pal=1, hi=1), rgbi={"#052962": 1}),
    "verge": dict(logo="verge.svg", bg="#131313", colors=[WHITE], height=24,
                  rules=[("#3CFFD0", 2), ("#5200FF", 2)],
                  card=dark("#131313", "#3CFFD0", "#5200FF", body="#A0A0A0"),
                  atari={"#3CFFD0": 0xBC, "#5200FF": 0x68}),
    "bloomberg": dict(logo="bloomberg.svg", bg=WHITE, colors=[BLACK], height=28,
                      rules=[("#2800D7", 2)],
                      card=light(BLACK, "#2800D7", "#2800D7"),
                      atari={"#2800D7": 0x74},
                      cga=dict(bg=1, pal=1, hi=1)),
    "df": dict(logo="df.png", bg="#4A525A", colors=["#DDDDDD"], height=36,
               rules=[("#606870", 2)],
               card=dark("#4A525A", "#9FB0C0", "#DDDDDD", title="#EEEEEE", body="#CCCCCC"),
               a2_card={"title": "blue"}),
    "aljazeera": dict(logo="aljazeera.svg", bg=WHITE, colors=["#FA9000"], height=30,
                      crop=(0, 0.37), text=("ALJAZEERA", DEJAVU_B, "#FA9000"),
                      rules=[("#FA9000", 2)],
                      card=light(BLACK, "#D07000", "#FA9000"),
                      atari={"#FA9000": 0x28, "#D07000": 0x26},
                      rgbi={"#FA9000": 6, "#D07000": 6}),
    "ars": dict(logo="ars.svg", bg="#232428", colors=["#FF4E00", WHITE], height=30,
                crop=(0, 0.34), text=("TECHNICA", DEJAVU_B, WHITE),
                rules=[("#FF4E00", 2)],
                card=dark("#232428", "#FF4E00", "#FF4E00"),
                atari={"#FF4E00": 0x38}),
    "wsj": dict(logo="wsj.svg", bg=WHITE, colors=[BLACK], height=22,
                rules=[(BLACK, 2)],
                card=light(BLACK, "#0274B6", BLACK),
                atari={"#0274B6": 0x94},
                cga=dict(bg=0, pal=1, hi=1), cga_card={"who": 0}),
    "stratechery": dict(logo="stratechery.svg", bg=WHITE, colors=["#FAA634", "#333333"],
                        height=26, rules=[("#FAA634", 2)],
                        card=light("#333333", "#C47A10", "#C47A10"),
                        atari={"#FAA634": 0x2A, "#C47A10": 0x26},
                        cga=dict(bg=15, pal=0, hi=0), rgbi={"#FAA634": 6, "#C47A10": 6}),
    "npr": dict(logo="npr.svg", bg=WHITE, colors=["#D62021", BLACK, "#237BBD"], height=28,
                card=light(BLACK, "#D62021", "#237BBD"),
                atari={"#D62021": 0x44, "#237BBD": 0x96},
                cga=dict(bg=15, pal=0, hi=0)),
    "hn": dict(logo="hn.svg", bg="#FF6600", colors=[WHITE, BLACK], height=24,
               border=WHITE, text=("Hacker News", VERDANA_B, BLACK),
               card=light(BLACK, "#828282", "#FF6600", body="#828282", bg="#F6F6EF"),
               atari={"#FF6600": 0x38, "#828282": 0x06},
               tms_card={"who": 6, "body": 1},
               rgbi={"#FF6600": 6, "#828282": 8}),
    "lifehacker": dict(logo="lifehacker.svg", bg=WHITE, colors=["#363636", "#6FB538"],
                       height=28, rules=[("#6FB538", 2)],
                       card=light("#363636", "#4E8F25", "#4E8F25"),
                       atari={"#6FB538": 0xC8, "#4E8F25": 0xC6},
                       cga=dict(bg=15, pal=0, hi=0), rgbi={"#4E8F25": 2}),
    "mittr": dict(logo="mittr.svg", bg="#130524", colors=[WHITE], height=24,
                  rules=[(WHITE, 2)],
                  card=dark("#130524", "#B8A9D9", WHITE),
                  atari={"#130524": 0x52, "#B8A9D9": 0x6A},
                  a2_card={"title": "violet", "who": "blue"}),
    "csstricks": dict(logo="csstricks.svg", bg=WHITE, colors=["#FF7A18", "#C02060", "#111111"],
                      height=30, crop=(0, 0.36), text=("CSS-TRICKS", DEJAVU_B, "#111111"),
                      rules=[("#FF7A18", 2)],
                      card=light("#111111", "#C02060", "#E85A00"),
                      atari={"#FF7A18": 0x38, "#C02060": 0x46, "#E85A00": 0x36},
                      cga=dict(bg=15, pal=0, hi=0), rgbi={"#FF7A18": 6, "#E85A00": 6}),
}
