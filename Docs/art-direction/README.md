# Art direction: HUD and menus

Jaymin's references (AI mockups, kept for direction only: no pixels are used in the game):
- `ref_hud_vitals.jpg`: the vitals. The Sunsum (Health) crescent bar in bronze and wood with a web-patterned amber fill and a medallion, horned end caps, and two round gauges: Adwene (teal) and Honhom (violet, with a radial meter).
- `ref_menus.jpg`: the menus. Ornate dark wood frames with gold filigree and corner webs, warm dusk light, a gold highlight band on the selected item, PS4 button prompts.

## What is in the game now (Week 4)
- **HUD** (`Source/Ananse/UI/AnanseHUDWidget.cpp`): the Sunsum bar top left, with Adwene and Honhom side by side under it. Stacked, they covered the path ahead on the left of the screen. **Adwene** shows a calm mind: Slip readiness, with its cooldown as a teal arc. **Honhom** shows Odomankoma's Wake as the violet arc. Boss bars stay plain for now: the Sunsum frame is for Ananse only, and Jaymin is sending the art for major and minor bosses.
- **Menus** (`Source/Ananse/UI/AnansePauseMenuWidget.cpp`): a 9-slice wood-and-gold panel (`T_UI_Panel`, margin 0.27).
  - Start menu: over the live dusk village with a haze. It has the title, a web, New Journey, Continue (greyed when there's no save), Options, Credits and Quit.
  - Pause menu: a misty forest with the Ananse portrait (from our own render), and Resume, Settings, Restart from shrine and Quit to title.
  - Settings, Controls, Twi glossary and Credits use the same frame.
  - Footer prompts use PS4 glyphs. The selected row sits on a gold band.
- **Textures**: made by `Tools/art/scripts/build_ui.py` and imported by `Tools/art/scripts/import_ui.py` into `/Game/Ananse/UI/Textures`.
- **Fonts**: Cinzel (titles, story card titles) and Alegreya Sans (menu items, prompts, HUD labels), both under the SIL Open Font License, downloaded from github.com/google/fonts with Jaymin's OK. They are in `Content/Ananse/UI/Fonts` with their licence files (`*-OFL.txt`), staged with the game and loaded at runtime (`AnanseUIArt::TitleFont` / `BodyFont`).
- Screenshots: `screenshots/before_*.png` and `after_*.png`.

## Later (out of scope for the 4 Jan build)
- The pause menu's Map, Skill Web, Inventory and Journal entries. The list is laid out so they slot in under the heading.
- **Skill Web**: a radial web with Combat, Traversal and Trickster branches. Nodes unlock along the threads, with a tooltip that shows the name, the effect and a cost in Anansesem.
- **Inventory / Asuman charms**: a Primary Staff slot, 3 charm slots and a charm list (for example a Ntontan charm for longer silk binds, an Osebo pelt for quicker slips, Bia water for health regen near water).
- Carved-gold title lettering (a title texture or the Cinzel font with a gold gradient material).
