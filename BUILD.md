# Build 4.2.16

Windows x64, OBS Studio 33.0.3 SDK with libobs, frontend API and Qt6 libraries; Visual Studio 2022 Build Tools (C++20). Set MUSICOVERLAY_OBS_SDK to the SDK root (contains obs.lib, obs-frontend-api.lib, qt6/include & qt6/lib, obs-studio-33.0.3/libobs & frontend/api). Run build-native.cmd. The Node runtime directory must contain node.exe + LICENSE, exact SHA checked by assemble_payload.py. From source root: `python assemble_payload.py native-build/music-overlay-native.dll <NODE_DIRECTORY> payload`, then `python installer/build_installer.py payload installer/build-final`.

Backend tests: `node --test backend/plate-only4211.test.cjs backend/media-pin425.test.cjs backend/local-clock426.test.cjs backend/connectors/vlc-local.test.js`. Browser geometry: `node backend/plate_ui4216_browser.cjs <PLAYWRIGHT_MODULE> <CHROME_EXE>`. Tests use synthetic metadata, not media playback.

Text row pixel/geometry QA: `node backend/text_rows4216_browser.cjs <PLAYWRIGHT_MODULE> <CHROME_EXE>` (synthetic metadata, optional MO_QA_OUT, exact shipped UI only).
