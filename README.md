# Yomu — trình đọc EPUB cho Linux

Yomu là app đọc sách EPUB viết bằng **C++ / Qt 6 (QML + Qt WebEngine)**, giao diện lấy cảm hứng từ Apple Books, chạy native trên **KDE Plasma** (dùng style Breeze khi có) và **GNOME**.

- Thư viện nằm trong **một thư mục Google Drive** (của bạn hoặc được chia sẻ với bạn), tải sách về để đọc offline.
- **Tiến trình đọc, dấu trang, đánh dấu (highlight) và ghi chú được đồng bộ** qua thư mục ứng dụng riêng tư trên Drive (`appDataFolder`) — mở máy khác là đọc tiếp đúng trang.
- Phân trang kiểu sách (1 hoặc 2 trang), 7 chủ đề màu (Gốc, Giấy, Dịu, Tập trung, Trầm, Đêm, Đen), **chọn bất kỳ font nào cài trên máy**, cỡ chữ, giãn dòng, lề, căn đều, ngắt từ, chữ đậm.
- Mục lục, dấu trang, highlight 5 màu + ghi chú, **tìm kiếm toàn văn không dấu** (“tieng viet” tìm được “tiếng Việt”).
- Nhập file EPUB từ máy (kéo thả / mở bằng Yomu), lọc & sắp xếp thư viện.
- Giao diện **Tiếng Việt / English**, đổi ngay trong Cài đặt.

## Cài đặt

### Ubuntu 24.04 (.deb, Qt 6.4 của hệ thống)

```bash
sudo apt install ./dist/yomu_0.1.0_amd64.deb
```

### Flatpak (mọi distro, runtime KDE 6.10)

```bash
flatpak install --user dist/yomu.flatpak
flatpak run io.github.yomu_reader.Yomu
```

## Kết nối Google Drive

Google bắt buộc mỗi app desktop có một *OAuth client*. Tạo một lần (miễn phí, ~5 phút):

1. Vào <https://console.cloud.google.com/>, tạo project mới (ví dụ “Yomu”).
2. **APIs & Services → Library**: bật **Google Drive API**.
3. **APIs & Services → OAuth consent screen** (Google Auth Platform):
   - User type: **External**, điền tên app và email.
   - **Data access / Scopes**: thêm `.../auth/drive.readonly` và `.../auth/drive.appdata`.
   - **Audience**: thêm email của bạn vào *Test users*.
     > Lưu ý: khi app ở trạng thái *Testing*, Google cho refresh token hết hạn sau 7 ngày (phải đăng nhập lại).
     > Bấm **Publish app** (chuyển sang *In production*, không cần xác minh khi dùng cá nhân) để tránh việc này;
     > khi đăng nhập sẽ có cảnh báo “Google hasn’t verified this app” → *Advanced* → *Go to Yomu*.
4. **Credentials → Create credentials → OAuth client ID → Application type: Desktop app**.
5. Mở Yomu → **Cài đặt → Google API Client**, dán *Client ID* và *Client secret*.
6. **Cài đặt → Google Drive → Đăng nhập** (mở trình duyệt), rồi **Thư mục thư viện → Chọn…**:
   chọn thư mục trong danh sách (gồm cả thư mục “Shared with me”), hoặc dán link chia sẻ thư mục.

Có thể “nướng” sẵn client vào bản build: `-DYOMU_GOOGLE_CLIENT_ID=... -DYOMU_GOOGLE_CLIENT_SECRET=...`
(client secret của app desktop không thật sự bí mật — Google coi đó là public client, bảo vệ bằng PKCE).

**Quyền truy cập**: Yomu chỉ xin `drive.readonly` (đọc file sách) và `drive.appdata` (thư mục ẩn riêng của app để lưu `yomu-sync.json`).
Yomu không bao giờ ghi/xoá file trong thư mục sách của bạn. Refresh token được lưu trong keychain hệ thống (KWallet / GNOME Keyring) qua QtKeychain.

## Phím tắt khi đọc

| Phím | Tác dụng |
|---|---|
| ← → / Space / PgUp PgDn / lăn chuột | Lật trang |
| Click mép trái / phải trang | Lật trang; click giữa: ẩn/hiện thanh công cụ |
| Ctrl+T | Mục lục, dấu trang, đánh dấu |
| Ctrl+F | Tìm trong sách |
| Ctrl+D | Đánh dấu / bỏ đánh dấu trang |
| Ctrl + / Ctrl − | Tăng / giảm cỡ chữ |
| F11 | Toàn màn hình |
| Esc | Đóng bảng / thoát toàn màn hình / về thư viện |

## Build từ mã nguồn

```bash
scripts/build-deb.sh       # Docker ubuntu:24.04 → build, chạy test, đóng gói dist/*.deb
scripts/build-flatpak.sh   # flatpak-builder (KDE 6.10) → build, chạy test trong sandbox, dist/yomu.flatpak
```

Build trực tiếp (cần Qt ≥ 6.4: Quick, QuickControls2, WebEngineQuick, WebChannel, Sql, Svg, Qt5Compat; zlib; tuỳ chọn QtKeychain):

```bash
cmake -S . -B build -G Ninja && ninja -C build && (cd build && ctest)
./build/src/app/yomu
```

## Kiến trúc

```
src/core/            thư viện lõi (không phụ thuộc QML/WebEngine) — được unit test
  util/              ZipArchive (zlib), XmlUtil, FileHash, JsonTranslator (i18n JSON + số nhiều)
  epub/              EpubBook (OPF/NCX/nav, bìa), TextExtractor, BookSearch (không dấu)
  library/           Types, Database (SQLite)
  sync/              SyncDocument: JSON đồng bộ + thuật toán gộp (giao hoán, idempotent, tombstone)
  drive/             DriveApi (URL/JSON thuần), DriveClient (Drive v3 bất đồng bộ)
  auth/              GoogleAuth: OAuth 2.0 loopback + PKCE, TokenStore
  reader/            ReaderStyle (theme → CSS), ChapterDocument, ContentRegistry (scheme yomu://)
  app/               AppSettings, LibraryModel/Proxy, LibraryService, SyncService, ReaderSession
src/app/             main, AppController, SchemeHandler (WebEngine), LanguageManager, KeychainTokenStore
  qml/               giao diện (Theme, thư viện, trang đọc, cài đặt…)
  web/               reader.js / reader.css chạy trong trang sách (phân trang cột, highlight, chọn chữ)
  i18n/              vi.json, en.json
tests/               QtTest — 20 bộ test (ctest)
```

**Vị trí đọc** được lưu dưới dạng *chỉ số chương + offset ký tự* trong văn bản hiển thị của chương
(cùng một định nghĩa ở C++ `text::visibleText()` và JS `buildIndex()`), nên vẫn đúng khi đổi font, cỡ chữ hay kích thước cửa sổ, và đồng bộ được giữa các máy.

**Đồng bộ**: mỗi sách được nhận diện bằng MD5 của file (Drive cung cấp sẵn `md5Checksum`), nên cùng một cuốn trên các máy khớp nhau mà không cần tải về trước. Tiến trình: bản mới nhất thắng; dấu trang/highlight: hợp theo id, chỉnh sửa mới nhất thắng, xoá được ghi bằng tombstone (giữ 180 ngày).

**Dữ liệu cục bộ**: `~/.local/share/yomu/yomu/` (Flatpak: `~/.var/app/io.github.yomu_reader.Yomu/data/yomu/yomu/`), cài đặt ở `~/.config/yomu/yomu.conf`.

**Bảo mật**: thẻ `<script>` và thuộc tính `on*=` trong sách bị loại bỏ trước khi hiển thị; trang sách chạy trong scheme riêng `yomu://`, không truy cập được file cục bộ hay mạng.
