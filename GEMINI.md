# Project Rules — `evkbmimxrt1170_lvgl_guider_cm7`

On every chat working on this project:

1. **Update learning notes** whenever a new bug, root cause, hardware finding, build quirk, or useful engineering lesson is discovered:
   - `docs/geminilearning.md`
   - `docs/alllearning.md`
2. **Update `docs/about.md`** whenever architecture, startup flow, drivers, UI behavior, build config, or hardware verification status changes, so it accurately reflects everything in the project and how it works.
3. **Log mistakes / failed fixes / corrections** in `docs/antigravity_logs.md`.
4. **Never click "Manage SDK Components"** in MCUXpresso IDE (it overwrites LVGL 8.3.2 with LVGL 9.4.0 and re-adds duplicate SDK folders).
