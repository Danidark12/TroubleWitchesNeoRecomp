# Translating Trouble Witches Neo!

## Summary

A translation (for example to Brazilian Portuguese) is **possible** and needs **no code changes**. Almost all of the text is stored as images, though, so the work means redrawing images, not editing text files. Most of that drawing can be automated.

## Where the text is

| Content | Files (inside `Data\TEXTURE\XBOX\`) | Count |
|---|---|---|
| Story dialogue | `STORY_TEXT\M?PC##_###.BMP` | 1,572 lines × 3 languages |
| Shop lines | `M?SHOP_#.BMP` | 149 per language |
| Weapon names | `M?WPON*.BMP` | 18 per language |
| Warning screen | `WWINE` / `WWINJ` | 2 |
| Menus, titles, HUD (English versions) | `*_E.BMP` | ~282 |

In the file names, `?` stands for the language: `J` = Japanese, `E` = English, `F` = French.

- Story lines are 760×128 or 760×168 BMPs: white text with a dark outline, on a transparent background.
- The script files (`DATA\SCENARIO\SCENARIO_PC##.CSV`) only contain the Japanese text and the commands that show each image. The game never draws text from them, so editing them does not translate anything.

## The game's language

The game should pick its text images from the console language (it reads it with `XGetLanguage`). That language is the **Game language** option in the menu (`kernel.user_language` in `twneo.toml`):
- `1` = English (`ME…` images).
- `2` = Japanese (`MJ…` images).
- `4` = French (`MF…` images).

A Portuguese translation replaces the **English** images (`ME…`, `*_E`), so players keep the game in English.

## Proposed workflow

1. **Extract** all textures (menu → *Extract textures*).
2. **Get the source text.** Run OCR on the 1,572 English story images (the text is clean white on a flat background, so OCR is reliable). The result is a spreadsheet: `file | English | Portuguese`.
3. **Translate** in the spreadsheet. A line must fit in the same box, so use 2–3 lines per image at most, as the original does.
4. **Render automatically.** A small script draws each Portuguese line into a BMP of the same size and style: a rounded font, white fill, dark outline, transparent background. It can also render at 2x for sharper text, since the mod loader accepts integer upscales.
5. **Edit by hand** the ~300 menu/HUD images (`*_E`, shop, weapons). They have custom lettering, so they need an image editor.
6. **Package** the images as a mod: `game\mods\<name>\Data\TEXTURE\XBOX\...` (same paths as the originals) plus a `mod.ini` with `name=` and `language=` (the XLanguage it replaces, 1 = English). The mod then appears under **Game language** in the menu.

## Size of the job

- Story + shop + weapons: ~1,740 lines of text. This is the bulk of the job, but it is pure translation plus automatic rendering.
- Menus/HUD: ~300 images to redraw. Many are single words.

A translation can ship as a zip that people unzip into the `game` folder. It holds only the new images and none of the original files.
