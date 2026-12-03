# Translations

Each zip here is a language for the game. When a release is made (`scripts/make_release.ps1`),
it is unpacked into the release as `game\mods\<name>\`, so it comes installed. It then shows
up under **Game language** in the options menu.

- `pt-br.zip`: Brazilian Portuguese (story, shop, items, system messages, menu
  descriptions, and Original Mode shop, tutorial and endings). Images are in the game's own BMP format.

Sources:
- `pt-br-source/`: the text, one line per image (file name, tab, text).
- `tools/render.py`: draws story, shop and system images from that text.
- `tools/captions.py`: draws the menu description images.
- `tools/original.py`: Original Mode images (shop and weapons scaled from Arrange, tutorial and endings from `pt-br-source/ORIGINAL.tsv`).
- `tools/original_ui.py`: Original Mode description lines (select screen, difficulty prompt, tutorial skip hint).
- `tools/menu_lang.py`: Japanese and French text of the options menu (generates `src/twneo_menu_lang.cpp`).
