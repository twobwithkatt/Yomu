# Yomu — an EPUB reader for Linux

Yomu is a modern EPUB reader written in **C++ / Qt 6 (QML + Qt WebEngine)** with an Apple Books–inspired interface. It runs natively on **KDE Plasma** (using the Breeze style when available) and **GNOME**.

- Your library lives in **a Google Drive folder** — your own or one shared with you. Books are downloaded for offline reading.
- **Reading progress, bookmarks, highlights and notes sync** through a private app folder in your Drive (`appDataFolder`), so you can pick up on another computer exactly where you left off. If another device read further, Yomu offers to jump there.
- Book-like pagination (one or two pages), 7 themes (Original, Paper, Calm, Focus, Quiet, Night, Black), **any font installed on your system**, adjustable size, line spacing and margins, justification, hyphenation, bold text.
- Table of contents, bookmarks, highlights in 5 colors with notes, and **accent-insensitive full-text search** ("tieng viet" finds "tiếng Việt").
- Import local EPUB files (drag & drop or "Open with Yomu"); filter and sort the library.
- **English / Vietnamese** interface, switchable at runtime in Settings.

## Install

### Ubuntu 24.04 (.deb, uses the system Qt 6.4)

Download the `.deb` from [Releases](https://github.com/twobwithkatt/Yomu/releases) (the `nightly` pre-release is built from every push to `main`), then:

```bash
sudo apt install ./yomu_*_amd64.deb
```

### Flatpak (any distribution, KDE 6.10 runtime)

The recommended build for **KDE Plasma 6**: it ships the KDE runtime, so controls use the native Breeze style and follow your Plasma color scheme, and tokens go to KWallet. Download `yomu.flatpak` from [Releases](https://github.com/twobwithkatt/Yomu/releases), then:

```bash
flatpak install --user yomu.flatpak
flatpak run io.github.yomu_reader.Yomu
```

> Ubuntu/Kubuntu 24.04 still ship Plasma 5, so the native `.deb` uses the Fusion style there.
> Native builds on Plasma 6 distributions pick Breeze automatically when `org.kde.desktop` (qqc2-desktop-style) is installed.

## Connect Google Drive

Google requires every desktop app to have an *OAuth client*. Create one once (free, ~5 minutes):

1. Open <https://console.cloud.google.com/> and create a project (e.g. "Yomu").
2. **APIs & Services → Library**: enable the **Google Drive API**.
3. **Credentials → Create credentials → OAuth client ID** and pick **User data**:
   - **OAuth consent screen**: app name, support and developer email. Leave the logo empty (uploading one requires verification).
   - **Scopes**: add `https://www.googleapis.com/auth/drive.readonly` and `https://www.googleapis.com/auth/drive.appdata`.
   - **Application type: Desktop app**.
4. **Google Auth Platform → Audience**: add your Google account under **Test users**.
   > While the app is in *Testing*, Google expires refresh tokens after 7 days (you will be asked to sign in again).
   > To avoid that, fill in the home page and privacy policy links on the **Branding** page and press **Publish app**.
   > Unverified apps work for up to 100 users; on sign-in choose *Advanced → Go to Yomu*.
5. In Yomu open **Settings → Google API Client** and paste the *Client ID* and *Client secret*.
6. **Settings → Google Drive → Sign In** (a browser window opens), then **Library folder → Choose…**:
   pick a folder from the list (including folders shared with you) or paste a folder share link.

The client can be baked into a build: `-DYOMU_GOOGLE_CLIENT_ID=... -DYOMU_GOOGLE_CLIENT_SECRET=...`
(for desktop apps Google treats the secret as public; the flow is protected with PKCE).
In GitHub Actions, set the repository secrets `YOMU_GOOGLE_CLIENT_ID` and `YOMU_GOOGLE_CLIENT_SECRET`.

**Permissions**: Yomu only requests `drive.readonly` (read your book files) and `drive.appdata` (a hidden folder, private to the app, holding `yomu-sync.json`).
It never writes to or deletes anything in your book folder. The refresh token is kept in the system keychain (KWallet / GNOME Keyring) via QtKeychain.

## Reader shortcuts

| Key | Action |
|---|---|
| ← → / Space / PgUp PgDn / mouse wheel | Turn page |
| Click the left / right edge | Turn page; click the middle to show/hide the toolbar |
| Ctrl+T | Contents, bookmarks & highlights |
| Ctrl+F | Search in book |
| Ctrl+D | Bookmark / un-bookmark the page |
| Ctrl + / Ctrl − | Larger / smaller text |
| F11 | Full screen |
| Esc | Close panel / leave full screen / back to library |

## Building from source

```bash
scripts/build-deb.sh       # Docker ubuntu:24.04 → build, run tests, package dist/*.deb
scripts/build-flatpak.sh   # flatpak-builder (KDE 6.10) → build, run tests in the sandbox, dist/yomu.flatpak
```

Direct build (Qt ≥ 6.4: Quick, QuickControls2, WebEngineQuick, WebChannel, Sql, Svg, Qt5Compat; zlib; QtKeychain optional):

```bash
cmake -S . -B build -G Ninja && ninja -C build && (cd build && ctest)
./build/src/app/yomu
```

CI (`.github/workflows/build.yml`) builds and tests every push and pull request. Pushes to `main` update the `nightly` pre-release; pushing a tag `vX.Y.Z` creates a release with the `.deb`.

## Architecture

```
src/core/            core library (no QML/WebEngine dependency), unit tested
  util/              ZipArchive (zlib), XmlUtil, FileHash, JsonTranslator (JSON i18n + plurals)
  epub/              EpubBook (OPF/NCX/nav, covers), TextExtractor, BookSearch (accent-insensitive)
  library/           Types, Database (SQLite)
  sync/              SyncDocument: sync JSON + merge (commutative, idempotent, tombstones)
  drive/             DriveApi (pure URL/JSON helpers), DriveClient (async Drive v3)
  auth/              GoogleAuth: OAuth 2.0 loopback redirect + PKCE, TokenStore
  reader/            ReaderStyle (theme → CSS), ChapterDocument, ContentRegistry (yomu:// scheme)
  app/               AppSettings, LibraryModel/Proxy, LibraryService, SyncService, ReaderSession
src/app/             main, AppController, SchemeHandler (WebEngine), LanguageManager, KeychainTokenStore
  qml/               user interface (theme, library, reader, settings…)
  web/               reader.js / reader.css running inside the book page (column pagination, highlights, selection)
  i18n/              vi.json, en.json
tests/               QtTest — 20 suites (ctest)
```

**Reading position** is stored as *spine index + character offset* into the chapter's visible text
(the same definition in C++ `text::visibleText()` and JavaScript `buildIndex()`), so it survives font, size and window changes and is portable between devices.

**Sync**: books are identified by the MD5 of the file (Drive provides `md5Checksum`), so the same book matches across devices without downloading it first.
Progress: the newest wins — and merely opening a book does not count as reading, so a stale device cannot overwrite newer progress.
Bookmarks/highlights: union by id, latest edit wins, deletions are kept as tombstones for 180 days.

**Local data**: `~/.local/share/yomu/yomu/` (Flatpak: `~/.var/app/io.github.yomu_reader.Yomu/data/yomu/yomu/`), settings in `~/.config/yomu/yomu.conf`.

**Security**: `<script>` elements and `on*=` attributes are stripped from books before display; book pages run on a private `yomu://` scheme with no access to local files or the network.

## License

[MIT](LICENSE)
