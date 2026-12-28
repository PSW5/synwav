# SYNWAV

[English](README.md)

![SYNWAV 開始畫面，選了三角波](docs/card.png)

SYNWAV 將波形、ADSR 包絡與 FM 合成演算法等基礎合成器概念融入遊戲機制，透過多人連線對戰與即時視聽回饋，兼具遊戲性與教育意涵。韌體可直接透過手機安裝，也支援機器之間的點對點韌體傳輸與更新，無須透過電腦操作。此計畫以 AI 協作開發為實驗方法，探索電子樂器在遊戲互動、教育與開源社群共創上的可能性。

SYNWAV 在 M-VAVE FM-1 上執行。兩台或三台 FM-1 透過內建的 Wi-Fi 直接連線，不需要路由器，從一台送出的訊號會出現在另一台的螢幕上。擺放方式沒有限制，頂端相對時，可以看到訊號貫穿兩個螢幕。只有一台也能跟電腦對戰。

由藝術家[吳秉聖](https://pingshengwu.com)製作。

**0.23 beta。** 兩台和三台對戰都已經用實機確認過。

- [到 Instagram 看影片](https://www.instagram.com/reel/DhdaVlkq80R/)（21 秒，有聲音）
- [在瀏覽器裡看兩台對打](https://edu.pingshengwu.com/synwav/)
- [手冊](https://edu.pingshengwu.com/synwav/manual.html)
- [安裝](https://edu.pingshengwu.com/synwav/install.html)（透過 USB 安裝，電腦用 Chrome 或 Edge，iPhone 用 MIDIWeb Browser）。請先備份 FM-1。

<a href="https://www.instagram.com/reel/DhdaVlkq80R/"><img src="docs/film.jpg" width="270" alt="Instagram 上的 SYNWAV 影片"></a>

## 玩法

27 個琴鍵各對應螢幕上的一欄。

- 按下琴鍵，發射一顆聲波能量球，讓它沿著對應的欄位上升。
- 提早放開，能量球就在當下的高度爆開，碰到的東西收進庫存。
- 按住琴鍵，等能量球升過血條上緣。之後即使放開琴鍵，能量球也會繼續飛，落向對方的地面。
- 按 `OCT+` 可送出全部庫存，按 `OCT-` 可消耗四格庫存，補回一塊地面。

對戰前先調整音色。波形決定能量球的外觀，包絡線則影響爆炸範圍。

- 對戰前轉動 `SELECT` 調整波形。波形從 sine（圓形）依序變成 triangle（三角形）、saw（菱形）、square（方形），再回到 sine。每兩種波形之間有 16 格，聲音和圖形會逐格變化。按 `OCT+` 可直接跳到下一種完整的波形，按 `OCT-` 則跳到上一種。能量球的尾跡會顯示目前的波形。
- 轉動 `ALGORITHM`，可以從六種 FM 演算法選一種來改變音色，也可以關閉。演算法只影響聲音和起始畫面的波形。轉動 `PRESETS` 選顏色。
- 四顆旋鈕分別控制包絡線的 attack、decay、sustain 和 release。按住琴鍵可以試聽音色，螢幕上的長條也會依序填滿。
- 對戰時，按住琴鍵，包絡線會依序經過 attack、decay 和 sustain，放開琴鍵後進入 release。放開時長條越高，能量球爆開的範圍就越大。

進攻和攔截共用三顆能量球。每回合最長 75 秒，先贏兩回合的玩家獲勝。

## 連線

每個封包 64 bytes，包含傳送端的完整狀態和最近八個事件。漏掉一個封包，下一個就能補上。連線公開、不加密，只傳送遊戲資料。詳見 [docs/LINK.md](docs/LINK.md)（英文）。

## 用 FM-1 裝到另一台 FM-1

一台 FM-1 裝好 SYNWAV 後，就能把同一個版本裝到另一台 FM-1，不需要電腦。在起始畫面按住 HOME，再選擇用 USB 線或無線傳送。無線傳送需要兩台都安裝 SYNWAV 0.21 以上版本。接收端會先驗證作者的簽章，通過後才會更換韌體。USB 線和無線安裝都已經在實機上確認過。詳見 [docs/GIVE.md](docs/GIVE.md)。

## 自己編譯

在 Mac 上執行以下指令：

```sh
bash build.sh 0.23     # dist/synwav-0.23.fwsc
bash build-web.sh     # dist/app.wasm，需要 emscripten
```

`build.sh` 會下載固定版本的 [fm1-base](https://github.com/charlesvestal/fm1-base) 和編譯器，並核對編譯器的 SHA-256。編譯過程不會存取 FM-1。

## 授權

程式碼採用 GPL-3.0-only，見 [LICENSE](LICENSE)。連線說明 [docs/LINK.md](docs/LINK.md) 採用 CC BY 4.0，見 [LICENSE-docs](LICENSE-docs)：註明作者就能自由使用。網站與手冊的文字和圖片不在這個 repo 裡：© 2026 吳秉聖，保留所有權利。引用格式見 [CITATION.cff](CITATION.cff)。

用到的程式和各自的授權都列在 [docs/CREDITS.md](docs/CREDITS.md)。

非官方韌體，和 M-VAVE 沒有關係，安裝風險自負。M-VAVE 和 FM-1 是各自擁有者的商標。
