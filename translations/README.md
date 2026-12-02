# Translations

Each zip here is a language for the game. When a release is made (`scripts/make_release.ps1`),
it is unpacked into the release as `game\mods\<name>\`, so it comes installed. It then shows
up under **Game language** in the options menu.

- `pt-br.zip`: Brazilian Portuguese (story, shop, items, system messages and menu
  descriptions). Images are in the game's own BMP format.

Sources:
- `pt-br-source/`: the text, one line per image (file name, tab, text).
- `tools/render.py`: draws story, shop and system images from that text.
- `tools/captions.py`: draws the menu description images.
- `tools/menu_lang.py`: Japanese and French text of the options menu (generates `src/twneo_menu_lang.cpp`).
