# Localization (Q11, 2026-12-05)

Source: the Android APK (com.playgendary.tom 1.15.1), Unity TextAssets
`Language.<code>` (ResX XML, `<data name="str.key"><value>`). Ten languages:
en, de, es, fr, it, pt, ru, ja, ko, zh-CHT (`Language` = a copy of en).
412 keys in en; es and pt have one key more or less than en (handled: a
missing key falls back to English).

Fonts (APK `Font` assets, bitmap, no fallback chain in Unity):

| font | covers | grid |
|---|---|---|
| hm_pxl_01-Regular | ASCII, Latin-1 accents, Cyrillic, a few symbols | size 64, 8 texels a font pixel |
| hm_pxl_01_ch-Regular | kana + the Chinese/Japanese kanji the strings use | size 32, ~1 texel a pixel |
| hm_pxl_01_kr-Regular | the Hangul syllables the strings use | size 32, ~1 texel a pixel |

Coverage check (builder/totm_builder/totm/lang_art.py, at build): every kept string of every
language is drawable with these three fonts except `©` and the curly `’`;
a string with an undrawable character is replaced by the English one.

Deviation: in Unity a CJK glyph is drawn at F/32 a texel against F/64 for the
Latin font, i.e. ~5 font pixels high - unreadable at the PSP's 1 px a font
pixel. The CJK glyphs are kept at 2 texels a font pixel (~11 px) and moved
down to centre on the Latin caps line; in the reference-font text drawn 2+ px a
font pixel (ui.c ui_print: popup titles, home-bar tabs) they are halved back.

Runtime (src/common/lang.c): `tr(key)`, `tr_or(key, english)` (English keeps
the PSP layout's own tuned wording exactly), `{0}` substitution, UTF-8
decoding, glyph advances. Language chosen by Settings > language button
(cycles), saved as `lang=<code>` in the progress save. English draws exactly
as before (reference font in ui.c, hm_pxl_01 ASCII in app.c); other languages
draw ui.c text in hm_pxl_01 too, since the reference font is ASCII only.

Not translated (no APK key, or PSP-only text): Settings rows Ingame progress /
Load / Save / Reset / Game / 60 fps, credits body, "NOT ENOUGH COINS",
"UNLOCKS AT STAGE n" (the APK's str.btn.unlocksAt is the player rank, not
a stage: "LVL {0}", ru "ПОЛУЧЕНИЯ РАНГА {0}" - kept English on purpose), the
arcade pause menu's restart and 60 fps rows, save/load/reset popups, boot
screens. The arcade pause title/resume/end run use str.pause,
str.btn.continue, str.exit. Searched 2026-12-05: no other APK key matches
(only CONFIRM EXIT/REPLAY, GAME OVER, RESTORE PURCHASES exist).

Fitting (app.c): translations are often wider than the PSP layout's cells.
`rl_text_fit` fits a line to a width by first dropping the 1 px gap between
characters, then squeezing across (CJK is only squeezed). The shop cells
wrap texts with `rl_wrap` at 89 px (CJK up to 101 px, 12 px a line) and fit
each line; buttons too narrow at 1 px a font pixel use `rl_text_fit`.

Fan translation (2026-12-14): the builder's optional `--fan-translations` /
"Include fan translations" adds our own GPL-3.0 Ukrainian strings
(`builder/totm_builder/fan_translations.json`) as language `uk`, after the
APK's ten languages. The APK's Latin/Cyrillic font has Russian Cyrillic only
(no і/ї/є/ґ/І/Ї/Є/Ґ), so `lang_art.py` draws those eight glyphs on the same
5 px grid at build time and packs them with the other `hm_*` glyphs; the
engine's `lang_name()` maps `uk` to `str.language.ukrainian`. With the option
off the packed data is byte-identical to before.

Color (2026-12-14): the Color XAPK has no language TextAssets, only English
`CUI3` labels and congrats. The port's own GPL-3.0 translations of all 36
Color UI strings live in `builder/totm_builder/color_strings.json` for the
same ten locales plus fan-only `uk`, packed in the shared `TBL2` tables entry
and read by `src/common/lang.c`; the package's English text remains the
fallback. The Color `CFNT` font keeps `hm_pxl_01-Regular` and adds the needed
CJK glyphs from the package's `ch`/`kr` fonts and the eight Ukrainian glyphs
from `lang_art._uk_glyphs()`. Color's `ch` font carries simplified glyphs
only, so `zh-CHT` uses the available Chinese glyphs. `gfx_text` halves CJK
at scale 2+ as TotM's `cjk_k` does. The Color settings popup cycles the
languages and saves `lang <code>` in `PROGRESS.TXT`; a first run or an old
save without the token uses the PSP system language (unsupported languages
map to English).
