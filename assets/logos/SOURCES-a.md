# Logo sources (batch a)

Fetched 2026-12-04. Sites that refused plain curl (nytimes, ft, guardian: 403; reuters, bloomberg: not tried, per brief) use Wikimedia Commons, so their header and accent colours come from the brand's known palette, not from scraped CSS (marked "known, not scraped").

## bbc
- File: `bbc.svg` (white fill, 858.6x111). Combined by me: the white BBC three-block mark from the global nav (112x32 SVG) scaled to the masthead height, plus the "NEWS" SVG from the red masthead.
- Source: inline `<svg>` in https://www.bbc.co.uk/news (masthead `viewBox="0 0 430.6 111"` = NEWS; global nav `viewBox="0 0 112 32"` = BBC blocks)
- Header background: nav bar `#FFFFFF`; masthead bar `#B80000`
- Logo colours: `#FFFFFF` on the red masthead (BBC blocks are black `#000000` on the white nav)
- Accent: `#B80000` (BBC News red); text `#000000`
- Layout: thin white global nav (BBC blocks left, black) over a full-width red bar holding the white NEWS logo at left, then a nav row.

## techcrunch
- File: `techcrunch.svg` (white fill only, 149x16 lockup: TC mark + "TechCrunch")
- Source: https://techcrunch.com/wp-content/uploads/2026/05/tc-lockup-hp.svg (img in header)
- Header background: `#212623` (theme "black-500")
- Logo colours: `#FFFFFF`
- Accent: green `#0AA43E` (also `#0A8935`)
- Layout: dark header, small logo at left, nav links (Latest, Startups, Venture, Apple...) after it. The SVG is transparent, so draw it on dark.

## reuters
- File: `reuters.svg` (950x260)
- Source (fallback, site not fetched): https://upload.wikimedia.org/wikipedia/commons/9/9e/Reuters_logo_2024.svg (File:Reuters logo 2024.svg)
- Header background: `#FFFFFF` (known, not scraped)
- Logo colours: wordmark `#212223`, dot ring `#D64000`
- Accent: orange `#D64000`
- Layout: white header, logo at left or centred with a thin nav row below.

## kottke
- File: `kottke.png` (256x256 icon, a cream "K" on a watercolour wash)
- Source: https://kottke.org/images/2024/icons/256x256.png (the site's own logo icon, from its JSON-LD `logo`)
- Header background: `#FFFFFF` (light) / `#262523` (dark mode), from /templates/2024/css/main.css
- Logo colours: pink/red to yellow wash, roughly `#F0506E`, `#F6C860`, with a `#FFF8EE` K
- Accent: red `#CC0000` (error colour); text `#000000`
- Layout: the real header is a ring of textured colour circles (images hue-rotated per page) with "KOTTKE DOT ORG" on a circular path, at left. That is not a flat logo, so the icon stands in. Unsure: not the exact header look.

## nyt
- File: `nyt.svg` (185x25, black blackletter wordmark)
- Source (fallback, nytimes.com gave 403): https://upload.wikimedia.org/wikipedia/commons/5/58/NewYorkTimes.svg (File:NewYorkTimes.svg, 2019)
- Header background: `#FFFFFF` (known, not scraped)
- Logo colours: `#000000`
- Accent: none; black on white, hairline rules `#DFDFDF`
- Layout: white header with the wordmark centred, thin rules and a section nav row below.

## wired
- File: `wired.svg` (208x42, transparent bg, black boxes with knocked-out letters)
- Source: inline `<svg width="208" height="42">` in the header of https://www.wired.com
- Header background: `#FFFFFF`
- Logo colours: `#000000` (letters are transparent holes: on white they look white)
- Accent: black/white with red `#EB0000` links and `#D00000`
- Layout: white header, logo centred, thin rules, nav below.

## ft
- File: `ft.svg` (1054x86, wordmark; forced fill `#33302E`)
- Source (fallback, ft.com gave 403): https://upload.wikimedia.org/wikipedia/commons/6/68/Financial_Times_masthead.svg (File:Financial Times masthead.svg, 2019)
- Header background: salmon `#FFF1E5` (known, not scraped)
- Logo colours: `#33302E`
- Accent: salmon `#FFF1E5`, claret `#990F3D`, "FT pink" `#FCD0B1`
- Layout: salmon header, wordmark at left or centred, thin rule, nav.
- Unsure: Commons also has a 2026 corporate logo (stacked FT box + FINANCIAL TIMES, Sep 2026). I could not confirm which one the site header shows now.

## xkcd
- File: `xkcd.png` (185x83)
- Source: https://xkcd.com/s/0b7742.png (the `<img alt="xkcd.com logo">` in #topContainer)
- Header background: `#FFFFFF`
- Logo colours: slate `#6E7B91` on white, with `#000000` text
- Accent: `#6E7B91`; page text `#000000`
- Layout: logo (hand-drawn stick figure plus "xkcd.com" and a tagline) top centre, links list at left.

## guardian
- File: `guardian.svg` (295x97; I changed the fill `#121212` to `#FFFFFF`, because the header shows white on navy)
- Source (fallback, theguardian.com gave 403): https://upload.wikimedia.org/wikipedia/commons/7/75/The_Guardian_2018.svg (File:The Guardian 2018.svg)
- Header background: navy `#052962` (known, not scraped)
- Logo colours: `#FFFFFF` (original file `#121212`)
- Accent: yellow `#FFE500`, blue `#0077B6` / `#007ABC`, red `#C70000`
- Layout: navy header, large logo at top right, nav row beneath with a yellow underline on the active link.

## verge
- File: `verge.svg` (309x70; `currentColor` replaced with `#FFFFFF`)
- Source: inline `<svg viewBox="0 0 309 70">` in the header of https://www.theverge.com
- Header background: `#131313` (dark theme) or `#FFFFFF` (light theme, logo `#131313`); the site picks by OS theme
- Logo colours: `#FFFFFF` on dark (`#131313` on light)
- Accent: mint `#3CFFD0`, violet `#5200FF`
- Layout: bar with the logo at left, nav links and search at right; the mint/violet accent shows in the page below.

## bloomberg
- File: `bloomberg.svg` (257.8x47.6, black)
- Source (fallback, not fetched from the site): https://upload.wikimedia.org/wikipedia/commons/5/5d/New_Bloomberg_Logo.svg (File:New Bloomberg Logo.svg, 2017). A 2025 variant exists as Bloomberg_logo-2556aaa618.svg.
- Header background: `#FFFFFF` (known, not scraped)
- Logo colours: `#000000`
- Accent: `#2800D7` (Bloomberg blue/violet), `#FF7400` is not used in the header
- Layout: white header, logo at left, nav row, thin black rule.
