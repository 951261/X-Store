# X Store

### On-console open-source homebrew app for downloading, extracting, and converting Xbox, Xbox 360, XBLA, DLC, and Title Updates directly on the Xbox 360 — no PC required.

*Not affiliated with the [free60 project](https://free60.org).*

---

## Key Features (Fork Enhancements — `0.2.14g`)

### Fast, Resilient Downloader
- **Direct-to-Part Multi-Stream HTTPS Downloader:** Downloads large archives across parallel streams directly into FATX-safe split parts (`.7z.001`…) with byte-level `.resume` checkpoints.
- **Auto Wi-Fi / Ethernet Tuning & Adaptive Step-Down:** Automatically tunes stream count for wired vs. wireless connections and gracefully steps down on congestion or server throttling.
- **Transient HTTPS Probe Retry:** Automatically retries with backoff (up to 5 attempts) when Archive.org returns transient `408`/`429`/`500`/`502`/`503`/`504` errors or dropped headers on the initial probe, so single server hiccups don't abort a download or resume.

### Direct Single-Pass Streaming ZIP → GOD & ZIP → Folder
- **Direct ZIP → GOD (`convertZipToGod`):** Inflates `.iso` entries straight out of split `.zip` archives into staged GOD `Data0000..Data00xx` files, reads metadata via `GodDiscStream`, trims unused trailing padding to exact partial-trim size, chains Master Hash Tables, moves into `Hdd:\Content\0000000000000000\<TitleID>\<00007000|00005000>\`, and writes the unlocked `LIVE` header with NXE icons — **skipping the 7.3 GiB temp ISO extraction step completely**.
- **Direct ZIP → Folder (`convertZipToFolder`):** Streams `.iso` files straight out of `.zip` downloads into the target game folder (skipping `$SystemUpdate`) with no temp ISO when GOD mode is toggled off.
- **Unconditional Fallback:** Any unsupported `.zip`, `.7z`, out-of-order XISO, or streaming error cleans up staging and automatically falls back to the standard archive extraction + GOD/XEX conversion pipeline.
- **GOD Conversion (360 & Original Xbox):** Supports both Xbox 360 (`00007000`) and Original Xbox (`00005000`) titles.

### Multi-Stage Resume & Persistent 2-Stage Retry Queue
- **Enumerated Per-Item Temp Folders:** Normal queue items (`n1`, `n2`, …) and Priority ("Download Now") queue items (`p1`, `p2`, …) each use an isolated temp directory (`game:\work\items\<id>\`), preventing failed items from being overwritten and ensuring priority and normal IDs never collide.
- **3-Stage Verified Resume:**
  - **Stage 1 (`tmp.dl_part` + `.resume`):** Resumes interrupted downloads mid-file.
  - **Stage 2 (`tmp.dl_ok` + archive):** Skips download and runs Direct ZIP → GOD / ZIP → Folder (or archive extraction) from the verified archive.
  - **Stage 3 (`tmp.extract_ok` + ISO):** Skips download and extraction for fallback archives that already extracted their ISO.
- **Queue Priority & Persistent 2-Stage Retry Queue (`game:\work\store_retry_queue.txt`):**
  1. **Priority Queue (`p#`)** runs first.
  2. **Normal Queue (`n#`)** runs second.
  3. **Retry Queue** runs last — **Retry 1/2** resumes using the preserved per-item temp folder; if it fails again, temp is wiped and the item moves to the **back** of the retry queue for **Retry 2/2 (fresh)**; items that fail both retries are cleaned up and permanently logged to `game:\work\store_failed_log.txt`.
- **Disk Space Guard (10 GiB Floor):** Automatically purges the oldest Stage 1 retry temp folder (promoting it straight to Stage 2 fresh retry) if `game:\` free space drops below 10 GiB.
- **User Cancels Are Not Errors:** Pausing (`Start`) and canceling (`B`) leaves the item pending in its active queue with its temp folder intact for your next resume.

### Custom Sources (`.zip`, `.7z`, `.rar`, `.tar/` & Open Web Directories)
- **User-Editable `CustomSources.txt`:** Place a `CustomSources.txt` file next to `X-Store.xex` (see [CustomSources.example.txt](CustomSources.example.txt) for a full template) to add custom Archive.org repos, retro emulator libraries (PS1, NES, SNES, N64, Genesis, GBA, FBNeo, ScummVM, etc.), or local HTTP/HTTPS open directory indexes under **Custom Sources** in the main menu.
- **Direct `.zip/` & `.tar/` Bundle Browsing:** Pointing a `url` directly at an Archive.org `.zip/` or `.tar/` bundle (ending with `/`) caches its directory listing and lets you search and download **individual ROMs** directly — without downloading a 40+ GB bundle. Selecting any `[TAR]` entry in search results also lets you browse its contents on-demand.
- **FATX-Safe Extraction & Multi-Disc Merging:** Automatically shortens >40-char FATX filenames while preserving extensions and `(TNN)` track numbers, rewrites `.cue` `FILE "..."` references to match, and merges `(Disc 1)` / `(Disc 2)` into the same game subfolder.
- **Persistent Download History (`game:\downloaded_history.txt`):** Logs completed Archive.org item keys so X-Store prompts **"Already Downloaded"** at queue time even if extracted files are later moved or renamed.

---

## Requirements

- A JTAG/RGH hard-modded Xbox 360 **or** a console running BadUpdate / ABadAvatar / Peer Pressure
- An active internet connection on the Xbox 360 (wired Ethernet recommended)
- A free [Internet Archive account](https://archive.org/)

### **Not** Required
- Stealth Server
- Xbox Live
- Local PC / web server

---

## Setup & Internet Archive Login

For full setup instructions, see the [Setup Guide](docs/Setup%20Guide.md).

If you are setting up X Store for the first time (or updating from `0.2.12` or earlier), you must authenticate with a free [Internet Archive account](https://archive.org/signup):

### Option 1 — In-App Login (Easiest, standard email/password accounts)
1. Launch X Store and select **Re-login to the Internet Archive** (or follow the first-run prompt).
2. Enter your Internet Archive email address and password using the on-screen keyboard.
3. Credentials are encrypted with your console's Key Vault and sent exclusively over HTTPS.

> Note: If you created your Internet Archive account using **Sign in with Google**, use Option 2 below.

### Option 2 — S3 API Keys (Works with any Internet Archive account)
1. Sign in to Internet Archive and visit [https://archive.org/account/s3.php](https://archive.org/account/s3.php) to view your S3 Access Key and Secret Key.
2. Create a file named `ArchiveOrgKeys.txt` with your **Access Key on line 1** and **Secret Key on line 2**.
3. Copy `ArchiveOrgKeys.txt` into the **same folder as `X-Store.xex`** on your Xbox 360 (via USB or FTP).

---

## Updating

- Download the latest `X-Store.xex` from the [Releases](https://github.com/MickeeDee495/X-Store/releases) page and replace `X-Store.xex` on your console.
- Existing saved queues (`store_queue.txt`) and legacy `game:\tmp.7z.001` working files are automatically migrated on launch — no manual file edits required.

---

## Troubleshooting

| Issue | Solution |
| --- | --- |
| First search takes a few minutes | The first search for each category (Original Xbox, Xbox 360, or XBLA/DLC/TU) downloads and caches the Archive.org index. Subsequent searches load in seconds. |
| Cannot log in to Internet Archive | Double-check your email/password, or use `ArchiveOrgKeys.txt` (Option 2 above). |
| Download fails with transient server error | X Store automatically retries transient probe/stream errors and queues failed items into the 2-stage retry queue (`game:\work\store_retry_queue.txt`). Check `game:\work\store_failed_log.txt` for any permanently failed items. |
| Extraction or GOD conversion fails | Verify you have sufficient free space on `Hdd:\` / `game:\` and check that paths in `settings.txt` use `Hdd:\` (not `Hdd1:\`) for internal HDD paths. |

---

## Compiling from Source

See [COMPILING.md](COMPILING.md) and [how_it_works.md](how_it_works.md).

On Windows with the Xbox 360 SDK installed, you can build directly with:

```powershell
python build.py
```

---

## FAQ

- **Does this work with BadUpdate / ABadAvatar / Aurora / FSD?** Yes — it works on any homebrew-capable Xbox 360 and any dashboard that can launch `.xex` homebrew.
- **Does it require a stealth server or `launch.ini` changes?** No.
- **Does it run in the background?** No — keep X Store open while downloading and converting. If the console is interrupted or powered off, X Store will prompt to resume right where it left off on next launch.
- **How can I get the fastest speeds?** Use wired Ethernet instead of Wi-Fi, and keep **GOD** mode enabled to take advantage of direct single-pass ZIP → GOD streaming.

---

## Credits

Many thanks to the upstream author and open-source projects that made this possible:

- [X-Store](https://github.com/951261/X-Store) by 951261 (original project)
- [XboxTLS](https://github.com/JakobRangel/XboxTLS) by JakobRangel (TLS 1.2 / HTTPS)
- [Simple 360 Nand Flasher](https://github.com/Swizzy/XDK_Projects) by Swizzy (console output framework)
- [extract-xiso](https://github.com/XboxDev/extract-xiso) by XboxDev (on-console XISO extraction)
- [LZMA SDK](https://www.7-zip.org/sdk.html) (7z decompression)
- [miniz](https://github.com/richgel999/miniz) (ZIP streaming & decompression)
- [cJSON](https://github.com/DaveGamble/cJSON) (JSON parsing)
- [Internet Archive](https://archive.org/)
- Multi-select queueing (`X` to mark/unmark, `Y` to queue all marked) by [bvlxtelli](https://github.com/bvlxtelli)
- [OmniConvert360](https://github.com/MickeeDee495/OmniConvert360) by MickeeDee495 (on-console GoD conversion)

---

## Disclaimer

- This is homebrew software — run at your own risk.
- Depending on your local laws, downloading copyrighted material may be restricted. You are solely responsible for how you use this tool.
- Portions of this codebase were developed with AI assistance.
- Pull Requests are welcome!
