# PC Building Simulator — Proxy Mod (`version.dll`)

C++20 internal Mono proxy DLL cho **PC Building Simulator** (`Unity 2018.4.16f1`, x64).  
Không chỉnh sửa file game gốc trên đĩa — toàn bộ tính năng chạy trực tiếp trong bộ nhớ qua `mono.dll`.

## Tính năng (Hotkeys)

Mở game xong, cửa sổ console của mod sẽ hiện cùng các phím tắt sau:

| Phím | Chức năng |
|---|---|
| `F1` | In số **Cash** (`GetCash()`) và **Kudos / XP** (`GetKudos()`) hiện tại |
| `F2` | Cộng **+$10,000 Cash** (`CareerStatus::AddCash`) |
| `F3` | Cộng **+1,000 Kudos (XP)** (`CareerStatus::AddKudos`) |
| `F4` | Bật/tắt các Debug Menu ẩn có sẵn (`FuturLabDebugMenu`, `DebugMenu`, `DebugDLCMiscMenu`) |
| `F5` | Bật/tắt **Unlock DLC trong RAM** (`PartsDLCManager::IsDLCInstalled` -> trả về `true`, khôi phục byte gốc khi tắt) |
| `END` | Khôi phục patch RAM, tách thread Mono và ẩn console |

## Hướng dẫn cài đặt & sử dụng

1. Tải file `version.dll` mới nhất tại mục **[Releases](../../releases/latest)**.
2. Copy `version.dll` vào thư mục cài đặt game (nằm cạnh `PCBS.exe`), mặc định trên Steam là:
   ```text
   C:\Program Files (x86)\Steam\steamapps\common\PC Building Simulator\
   ```
3. Mở game bình thường (qua Steam hoặc chạy trực tiếp `PCBS.exe`).
4. Khi không muốn dùng nữa, chỉ cần xóa file `version.dll` khỏi thư mục game.

## Tự build từ Source

Yêu cầu: **Visual Studio 2022** hoặc **Build Tools for Visual Studio 2022** (Desktop development with C++).

```bat
git clone https://github.com/dangthailinh/PCBS-ProxyMod.git
cd PCBS-ProxyMod
build.bat
```

File output sẽ nằm tại `build\version.dll`.
