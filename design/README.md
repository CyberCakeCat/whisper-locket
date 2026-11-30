# Brass sky: the screen drawings

`components/` holds every drawing as a design-canvas component (`.dc.html`): the animals, the sun and moon, the sky and the six screens.
`tools/` renders them to PNG:

- `dc_render.js` turns a component (with the parts it imports) into plain HTML
- `shoot.py` photographs that HTML with Chrome (Playwright), 2x, see-through background
- `sheets.py` builds the picture sheets used in the guide

Setup: put the components in `tools/src/`, and get the Doto font with `npm pack @fontsource/doto` (unpack it next to the scripts).
These are pictures for the guide. For the firmware, the pictures go through `render_art.py` and `to_lvgl.py` (in the firmware's `extras/tools`).
