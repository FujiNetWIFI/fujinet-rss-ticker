# Logo sources (batch b)

Fetched 2026-12-04. Colours come from the site's CSS/SVG unless marked "sampled".

## df: Daring Fireball
- File: `df.png` (720x168, 4-bit palette PNG with alpha; star + "DARING FIREBALL" wordmark, drawn at 2x for a 56px-high banner)
- URL: https://daringfireball.net/graphics/logos/ (the `<img src>` in `#Banner`)
- Header background: `#4a525a` (page body, fireball_screen.css; there is no separate header bar)
- Logo colours: `#dddddd` (sampled; light grey on transparent)
- Accents: link/hover slate `#555e66`, `#606870`; dotted rule colour `#606870`
- Layout: logo at left (300px column) on a dark blue-slate page, no bar or rule, sidebar below.
- Also `/graphics/dfstar.svg` exists (star only, mask-icon colour `#4a525a`); not used.

## aljazeera: Al Jazeera English
- File: `aljazeera.svg` (inline header `<svg viewBox="0 0 166 60">` extracted, xmlns kept)
- URL: https://www.aljazeera.com (inline in `header.site-header .site-logo`)
- Header background: `#ffffff` (`.site-header`, with a light drop shadow)
- Logo colours: `#fa9000` (orange square and the "ALJAZEERA" Latin wordmark), `#ffffff` (calligraphy mark in the square)
- Accents: orange `#fa9000`; text black `#000000`
- Layout: white bar, logo at left (60px high), menu/search icons right, no rule.

## ars: Ars Technica
- File: `ars.svg` (inline header `<svg viewBox="0 0 436 144.1">`, orange disc with "ars" + "TECHNICA")
- URL: https://arstechnica.com (inline in `#header-logo`)
- Header background: `#232428` (Tailwind `bg-gray-700` in app.405ba9fca00b63f8.css)
- Logo colours: `#ff4e00` (disc), `#ffffff` ("ars" letters and "TECHNICA")
- Accents: orange `#ff4e00`, green `#04cc74` (hamburger-menu tick), nav text light grey
- Layout: dark sticky bar, logo at left, uppercase section links to the right; no rule.

## wsj: The Wall Street Journal (FALLBACK, wsj.com refuses bots)
- File: `wsj.svg` (black blackletter masthead, Inkscape SVG, no fill set so it paints black)
- URL: https://commons.wikimedia.org/wiki/Special:FilePath/The_Wall_Street_Journal_Logo.svg
- Header background: `#ffffff` (not read from the site; known design)
- Logo colours: `#000000` (renders near-black)
- Accents: thin black rules above/below the masthead; blue `#0274b6` is WSJ's link/brand blue (from memory, unverified)
- Layout: centred masthead on white with thin rules and a nav row beneath.
- Unsure: Commons file is the current masthead as far as I know, but I could not compare against the live header.

## stratechery: Stratechery
- File: `stratechery.svg` (the header's `custom-logo`, viewBox 537x70)
- URL: https://stratechery.com/wp-content/uploads/2025/01/Stratechery-logo-1.svg
- Header background: `#ffffff` (white page; not explicitly verified in the theme CSS)
- Logo colours: `#333333` (slab-serif "STRATECHERY"), `#faa634` (orange nib-in-circle icon)
- Accents: orange `#faa634`, dark grey `#333333`
- Layout: icon + wordmark at left on white, nav links beside/below.

## npr: NPR (FALLBACK, npr.org returns 403)
- File: `npr.svg` (viewBox 3000x1000: red, black, blue blocks with white "n p r")
- URL: https://commons.wikimedia.org/wiki/Special:FilePath/NPR_new_logo.svg
- Header background: `#ffffff` (not read from the site)
- Logo colours: `#d62021` (red block), `#000000` (black block), `#237bbd` (blue block), `#ffffff` (letters)
- Accents: the same red/black/blue
- Layout: logo at left on a white bar, nav under it.
- Unsure: Commons copy matches the current 2013 logo; header colours are not confirmed from the live site.

## hn: Hacker News
- File: `hn.svg` (the boxed Y, viewBox 4 4 188 188, 18x18 native)
- URL: https://news.ycombinator.com/y18.svg
- Header background: `#ff6600` (`<td bgcolor="#ff6600">` in the page; the Y svg's own box is `#f60`)
- Logo colours: `#ff6600` (box), `#ffffff` (Y); the page draws a 1px white border round the img
- Text: "Hacker News" is bold Verdana, Geneva, sans-serif, 10pt, colour `#000000` (`.pagetop` is `#222222`, `.hnname` bold link black); nav links black, selected tab `#ffffff` (`.topsel`)
- Accents: grey `#828282` (subtext), page background `#f6f6ef`
- Layout: full-width orange bar, boxed Y at left, bold black "Hacker News" then small links; no rule.

## lifehacker: Lifehacker
- File: `lifehacker.svg` (viewBox 1497x414, framed wordmark)
- URL: https://lifehacker.com/images/lifehacker-logo.svg
- Header background: `#ffffff` (body has no background in light mode; `dark:bg-gray-800` in dark mode)
- Logo colours: `#363636` (frame and "HACKER"), green gradient `#6fb538` to `#38b588` ("LIFE")
- Accents: green `#6fb538`, teal-green `#38b588`
- Layout: logo at left (max 318px wide) on white, nav links to the right/below.

## mittr: MIT Technology Review
- File: `mittr.svg` (inline homepage header wordmark, viewBox 504x47.46; I set `fill="#ffffff"` because the site colours it by CSS: `.navbar__darkLogo svg{fill:#fff}`)
- URL: https://www.technologyreview.com (inline in `a.navbar__homepageLogo`)
- Header background: `#130524` (`--color-purple-background`, used for the homepage hero/header; fallback `--color-black-background` `#08090c`). The sticky/scrolled bar is white with a black wordmark.
- Logo colours: `#ffffff`
- Accents: purple `#130524`, purple spotlight `#230f3d`, black spotlight `#1c1c1c`; quick-links strip is a `#1c1c1c`/`#303030` gradient
- Layout: wordmark centred over the full width on a very dark purple, topic quick-links in a strip below.
- Unsure: purple vs black depends on the page's CSS variable; the logo is white either way.

## csstricks: CSS-Tricks
- File: `csstricks.svg` (composed by me from the header's two inline SVGs: the star `icon-logo-star` and the `icon-logo-text` wordmark; one viewBox 1100x390)
- URL: https://css-tricks.com (inline in `#site-header .logo`)
- Header background: `#ffffff` in light mode (`--surface-raised`), `#111111` in dark mode (`light-dark(#fff, gray-10)`), 1px `#676767` bottom border
- Logo colours: wordmark `#111111` (light mode; white in dark mode); star gradient `#ff7a18` to `#af002d` (40%) to `#319197`
- Accents: orange `#ff7a18` (hover), pink `#e52e71`, crimson `#af002d`, teal `#319197`
- Layout: sticky bar with a bottom border, wordmark at left; the star is a big decorative spinning mark that sits above the bar on the right in the live CSS. I put it left of the wordmark for the masthead.
- Unsure: the star placement is my composition, not the site's.
