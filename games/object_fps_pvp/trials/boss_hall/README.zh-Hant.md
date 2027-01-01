# 螢幕大廳的外觀試作（`v8-product-pvp-boss-hall-trial`，和室是 `v8-product-pvp-boss-zashiki-trial`）

只看場景、演出和畫面花的時間。沒有接進任何建置檔，不打算合併；出貨的內容也沒有動。人偶的模型檔不在版本庫裡，只放進不進版本庫的副本。

- `heap.hpp`：每一台螢幕的位置（圓牆的排法）。畫面和碰撞用同一份；`heap_main.cpp` 把地上那些的位置印給地圖用。
- `words.json`：左上角寫目前設定的畫面。
- `hall.hpp`：把牆合成十幾塊、放進中央的人偶、照距離演下去。可調的數字都在 `numbers.hpp`，大廳的兩個尺寸（`kSizes`）也在那裡，各是一張地圖。和室的間數、大小，襖、行燈、紅眼蔓延的數字也在那裡。
- `boss_hall.hlsl`：每台螢幕現在顯示什麼，由它自己的號碼和時間算出來，不另外存。眼睛用天空那張圖。
- `make_content.py`：複製遊戲的內容，每個尺寸多加一張小地圖，再加人偶，以及程式合成的開襖、關襖兩個聲音。
- `hook.hpp`：把大廳掛進遊戲的兩個世界，只在單機遊戲的畫面掛；遊戲和測試用同一份。
- `make_play.py`：複製遊戲的主程式，掛上大廳；`make.py`＋`cases.cpp`：不開視窗拍圖與計時。
- `run_mac.sh build｜play <版號>｜played｜pictures｜time`：暫時在 `tests/object_fps_pvp/CMakeLists.txt` 加 target，結束就還原。
