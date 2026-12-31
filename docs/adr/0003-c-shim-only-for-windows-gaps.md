# A small C shim, only for what Blood lacks

Blood has no system tray and no presentation-state detection, and no public way for a background task to wake the UI, so those calls live in a small C layer. Everything else is Blood, and new C needs a gap Blood cannot fill.
