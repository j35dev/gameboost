This is a Blood package (`package.blood` + `.blood` files).
Run `blood guide` for syntax/laws, `blood guide std` for typed stdlib signatures, and `blood guide list` for all topics.
Run `blood check` and `blood test` after edits (both auto-sync disk).
After `blood build --release -o GameBoost.exe`, run `python embed_icon.py` to embed the app icon resource (`gameboost.ico` from `gameboost-icon.png`); the window/taskbar icon itself is applied at runtime by `win_icon.c`.
