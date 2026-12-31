# Engine 啟動 Logo 的來源

依據：[啟動 Logo 的事前宣告](../../../../docs/architecture/target/v2/boot-logo-declaration.zh-Hant.md)第 4.4 節；使用者 2026-11-28 提供這張圖（「這個是logo」），並說「圖是我自己的」、Logo 下面的字「寫 GYO ENGINE」。

| 檔 | 來源 | 授權 |
|---|---|---|
| `gyo_boot_logo.png`（656×741） | 使用者 2026-11-28 提供的 1254×1254 webp（SHA-256 `c198eeb9f21dc18b855bf2d3c6f607ed011e95a3bd00bb0072a1cce7ce917ec0`；原檔放在主 checkout 的 `build/art-source/boot_logo/`，git 不追蹤）。用 `make_boot_logo.swift` 加工：縮成 640×640、依亮度把黑底轉成透明（圖案不改），下面加一行「GYO ENGINE」 | 圖：Copyright (c) 2026 yojinn-io。用 GYO-Engine 做的產品可以原樣顯示與散布，不能改圖（引擎顯示時的縮放與淡入淡出不算） |
| 「GYO ENGINE」這行字 | 用 BIZ UDPGothic 畫（`assets/object_fps_pvp/fonts/BIZUDPGothic-Regular.ttf`） | 字型是 SIL OFL 1.1（`assets/object_fps_pvp/LICENSES/BIZUDPGothic-OFL.txt`）；用字型畫出的圖不是字型本身，不受 OFL 約束，出處照樣寫在這裡 |
| `make_boot_logo.swift` | 加工的腳本（macOS 的 CoreGraphics、CoreText） | 本 repo 的程式 |

重做：

```bash
swift engine/modules/boot_logo/assets/make_boot_logo.swift <原檔> assets/object_fps_pvp/fonts/BIZUDPGothic-Regular.ttf engine/modules/boot_logo/assets/gyo_boot_logo.png
```
