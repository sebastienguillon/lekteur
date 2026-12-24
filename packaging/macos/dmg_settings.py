# dmgbuild configuration for Lekteur macOS installer DMG.
# Usage:
#   dmgbuild -s packaging/macos/dmg_settings.py \
#       -D app=/path/to/Lekteur.app \
#       -D icon=/path/to/lekteur.icns \
#       -D background=/path/to/dmg_background.png \
#       "Lekteur" output.dmg

import os

app_path = defines.get("app", "dist/macos-stage/Lekteur.app")
icon_path = defines.get("icon", "packaging/macos/lekteur.icns")
bg_path = defines.get("background", "packaging/macos/dmg_background.png")
app_name = os.path.basename(app_path.rstrip("/"))

# Use HFS+ (UDZO compressed) so Finder .DS_Store Icon View and `bless --openfolder`
# work reliably across all macOS versions, including headless CI runners.
format = "UDZO"
filesystem = "HFS+"
compression_level = 9

files = [app_path]
symlinks = {"Applications": "/Applications"}

# Custom DMG volume icon (also sets kHasCustomIcon on volume root)
icon = icon_path if os.path.isfile(icon_path) else None

# Retina-aware background (dmgbuild automatically combines @2x via tiffutil)
background = bg_path if os.path.isfile(bg_path) else "#EEF2F8"

# Clean fixed-size installer window with zero Finder chrome
window_rect = ((200, 140), (600, 380))
default_view = "icon-view"
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
sidebar_width = 180

# Icon view layout matching dmg_background.svg coordinates
arrange_by = None
grid_offset = (0, 0)
grid_spacing = 100
scroll_position = (0, 0)
label_pos = "bottom"
text_size = 13
icon_size = 112

icon_locations = {
    app_name: (160, 175),
    "Applications": (440, 175),
}
