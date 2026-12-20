# Truth in the Mirror

CSI2P2 期末專題（第 13 組）：用 C++ 和 [Allegro 5](https://liballeg.org/) 做的密室逃脫遊戲。
在兩個隔間、八面牆之間找道具、解機關，30 分鐘內從偽裝成鏡子的出口門逃出去。

## 資料夾結構

```
CSI2P2-final-group13/
├── game/                 遊戲本體（要編譯的就是這個資料夾）
│   ├── Main.cpp, Game.cpp  主程式、狀態機（開始選單 / 房間 / 暫停 / 結束畫面）
│   ├── view/             視角系統、物品欄、特寫
│   │   ├── RoomSetup.cpp 每一面牆的擺設和關卡狀態
│   │   └── room/*.inc    RoomSetup.cpp 依序 include 的各段（家具、道具、出口門…），不單獨編譯
│   ├── data/ shapes/     素材管理、幾何工具
│   ├── assets/           圖片、字型、音樂（執行時用相對路徑讀，所以要在 game/ 裡執行）
│   └── makefile
├── model/                課程提供的模板（沒有用在遊戲裡）
└── allegro/              Windows 用的 Allegro 函式庫，要自己下載放這裡（已在 .gitignore）
```

## 在 Windows 上編譯

### 1. 準備工具

| 需要的東西 | 版本 | 下載 |
|---|---|---|
| MinGW-w64（g++ 和 `mingw32-make`） | 8.1.0，x86_64、posix、seh | 課程提供的 `MinGW-w64-8.1.0.zip` |
| Allegro | 5.2.7.0 | [allegro-x86_64-w64-mingw32-gcc-10.2.0-posix-seh-static-5.2.7.0.zip](https://github.com/liballeg/allegro5/releases/download/5.2.7.0/allegro-x86_64-w64-mingw32-gcc-10.2.0-posix-seh-static-5.2.7.0.zip) |

1. 把 MinGW 解壓縮，將它的 `bin` 資料夾加進系統的 `PATH`，打開新的終端機確認 `g++ --version` 和 `mingw32-make --version` 都有反應。
2. 把 Allegro 的 zip 解壓縮到 **repo 根目錄**，解完要長這樣（makefile 會去 `../allegro` 找）：

```
CSI2P2-final-group13/allegro/include/allegro5/...
CSI2P2-final-group13/allegro/lib/liballegro_monolith.dll.a
CSI2P2-final-group13/allegro/bin/allegro_monolith-5.2.dll
```

### 2. 編譯

```powershell
cd game
mingw32-make            # 除錯版（預設），產生 game.exe
mingw32-make release    # 發行版（有最佳化，執行比較快）
```

想換執行檔的名字可以加 `OUT=名字`，例如 `mingw32-make release OUT=TruthInTheMirror`。
清掉執行檔：`mingw32-make clean`。

### 3. 執行

一定要在 `game/` 資料夾裡執行，遊戲才找得到 `assets/`：

```powershell
cd game
.\game.exe          # 開始遊戲
.\game.exe --test   # 測試模式：初始化完就結束，用來確認編譯和素材都正常
```

`game/` 裡已經放好執行需要的 DLL（`allegro_monolith-5.2.dll`、`allegro_monolith-debug-5.2.dll` 和 MinGW 8.1 的執行環境）。

### 用比較新的 g++ 編譯（例如 MSYS2、WinLibs）

`game/` 裡的 `libstdc++-6.dll`、`libgcc_s_seh-1.dll`、`libwinpthread-1.dll` 是 **MinGW 8.1** 版的。
用新版 g++ 編出來的 exe 會載入到這些舊 DLL，開不起來（錯誤碼 `0xC0000139`）；
新版 g++ 本身在 `game/` 資料夾裡執行時也可能因為同樣原因當掉。解決方法：

- 最簡單：照上面用 MinGW 8.1 編譯。
- 用新版 g++ 的話，把 libstdc++ 靜態連結，並把**同一個編譯器**的 `libgcc_s_seh-1.dll`、`libwinpthread-1.dll` 放在 exe 旁邊：

```powershell
mingw32-make release CC=g++ "CFLAGS=-static-libstdc++"
```

## 在 Linux / macOS 上編譯

需要先從原始碼裝好 Allegro 5.2.7.0（要有 pkg-config），步驟和 `.github/workflows/build-linux.yml`、`build-macOS.yml` 一樣：

```bash
# Ubuntu 需要的套件（macOS 用 brew 裝對應的套件）
sudo apt install build-essential cmake pkg-config libgl1-mesa-dev libx11-dev libxcursor-dev \
  libfreetype-dev libpng-dev libjpeg-dev libfreeimage-dev \
  libdumb1-dev libflac-dev libogg-dev libvorbis-dev libopusfile-dev libtheora-dev libwebp-dev \
  libphysfs-dev libsdl2-dev libgtk-3-dev
# 背景音樂是 mp3，Allegro 要有 minimp3 才讀得到：把 minimp3.h、minimp3_ex.h 放進 /usr/local/include 後再編 Allegro
wget https://github.com/liballeg/allegro5/releases/download/5.2.7.0/allegro-5.2.7.0.tar.gz
tar -xzf allegro-5.2.7.0.tar.gz
cd allegro-5.2.7.0 && mkdir build && cd build
cmake -DCMAKE_INSTALL_PREFIX=/usr/local -DWANT_PKG_CONFIG=ON -DWANT_SHARED=ON ..
make -j8 && sudo make install && sudo ldconfig /usr/local/lib

# 編譯並執行遊戲
cd game
make
./game --test
./game
```

Allegro 裝在別的地方時，可以用 `ALLEGRO_LIB_PATH`、`ALLEGRO_PKGCONFIG_PATH`、`ALLEGRO_INCLUDE_PATH` 指定（見 `game/makefile`）。

## 操作方式

- **開始**：在開始選單點右下角的 START，或按 Enter。
- **遊戲中**：用滑鼠點東西。點右下角的左右箭頭轉身。點物品欄的道具拿在手上，再點機關就會使用它；拿著道具時再點它一次，可以看特寫。
- **暫停**：點左上角的暫停鍵或按 P，暫停時計時會停。點 CONTINUE、播放鍵，或再按一次 P / Esc 繼續。
- **MENU**：回到開始選單，計時也會暫停。
- **結束畫面**：逃出去或 30 分鐘到了會跳到結束畫面，按 Esc 關閉遊戲。

## 使用的素材

- 字型 ADLaM Display：Google Fonts，SIL Open Font License。
- 《創造亞當》（米開朗基羅）：公有領域，來源 Wikimedia Commons。
- 其他圖片和音樂由組員提供。
