# Power in the Blood

The whole Bible, small enough to give to anything with a screen.

![The opening screen with a red cross, John 3 with the words of Christ in red, and a search for "living water"](assets/reader.png)

I wanted a Bible you could hand to anyone, on whatever they already own, and have it work with no account, no app store and no internet. So this is the complete Berean Standard Bible, written in [Blood](https://github.com/anomalyco/blood), in one program of 1.2 to 2.1 MB, depending on the machine. The words of Christ are in red. On a screen with no color, they're in bold.

It's free, and so is the text. Copy it, sell it, put it on a thousand USB sticks. You don't need to ask.

> For God so loved the world that He gave His one and only Son, that everyone who believes in Him shall not perish but have eternal life. John 3:16

## Get it

**Phone, tablet, school or work computer, anything locked down.** Open <https://baney75.github.io/power-in-the-blood/>. After the first visit it works offline. "Add to Home Screen" makes it an app.

**Mac, Linux, FreeBSD, Raspberry Pi, home routers, Android with Termux**

```sh
curl -fsSL https://baney75.github.io/power-in-the-blood/install.sh | sh
```

**Windows**, in PowerShell

```powershell
irm https://baney75.github.io/power-in-the-blood/install.ps1 | iex
```

Then type `pib`.

**A file to keep or pass on:**

| File | Good for |
| --- | --- |
| [One tiny file](https://baney75.github.io/power-in-the-blood/holy-bible.html), 960 KB | The smallest one. Save it, and it opens in a browser with no internet. The first time takes up to a minute or so, and after that it's usually instant. It can also hand out copies of itself, read the printed page and make new ones. |
| [Web page](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood.html), 1.6 MB | The full reader in one file. Email it, put it on a stick, open it in a browser. |
| [EPUB](https://baney75.github.io/power-in-the-blood/bible.epub), 1.7 MB | AirDrop it to an iPhone or iPad and it opens in Books. Also Kobo, and Kindle through Send to Kindle. |
| [PDF](https://baney75.github.io/power-in-the-blood/bible.pdf), 3.7 MB | Anything that opens a PDF, or a printer. Every chapter is in the outline. |
| [Web page with no scripts](https://baney75.github.io/power-in-the-blood/bible.html), 5.9 MB | Browsers where JavaScript is blocked, and file previews. |
| [USB kit](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood-USB-kit.zip) | Everything on one stick, with installers that need no internet. |

The programs aren't signed, because certificates cost money every year. If you download one in a browser, Windows may say it "protected your PC" (choose More info, then Run anyway) and a Mac may refuse to open it (right-click, then Open, or allow it in System Settings under Privacy & Security).

## Read

```
pib                         open the reader where you left off
pib john 3:16               print a verse, or a range such as 3:16-18
pib find living water       search every verse
pib topics afraid           passages for someone who is afraid
pib verse                   a verse for right now
pib understand              list the word studies and historic readings
pib understand John 3:16    read the verse, its study and cross-references
pib organize                print the offline sharing and recovery guide
pib organize check          check the Bible and cross-reference data
pib share                   give it to someone else
pib serve                   let everyone on this Wi-Fi read it in a browser
pib update --check          check for a newer build without changing anything
pib update                  install a newer build and keep one backup
```

In the reader, arrows and space move, `n` and `p` turn chapters, `/` finds a place or words, `b` lists the books, and `?` shows the rest. A mouse or a finger works too.

## Understand

Use `pib understand` with a chapter, verse or range within one chapter. Add `--notes` for the Bible's footnotes. Try `pib understand logos`, `pib understand H7965` or `pib understand Mark 5:41`. The index lists 18 short readings from five interpreters with Hebrew, Aramaic and Greek word notes. Each reading is a summary separate from the Bible text. The [sources](study/README.md) include the original commentaries and lexicon entries.

The reader includes 29,320 direct links selected from [OpenBible.info](https://www.openbible.info/labs/cross-references/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The arrow points to a related verse. “See also” lists verses that link back. Type `pib Romans 5:8` to follow a reference.

## Organize

Start with `pib organize start`. Use `share`, `keep` or `recover` for one part of the guide, or print the whole guide with `pib organize`. These commands only print instructions.

From the folder containing the trusted copy, run `./pib organize check` and `./pib John 3:16`. In PowerShell use `.\pib.exe` for both commands. Use the filename of the copy you are testing. It checks the embedded Bible and cross-reference bytes before decoding them and exits with an error on a mismatch. A passing CRC cannot authenticate the program or check every part of it. Compare the entire file against a trusted original before running it. Keep at least one tested copy unplugged.

## Updating the terminal reader

If your copy predates these commands, run the installer once to get them. Reading never checks the network. Updates use curl and a SHA-256 tool on Unix, or Windows PowerShell. They need permission to write beside the running program. On Windows, wait for PowerShell to print the result after the reader exits.

The updater trusts this project's GitHub Pages site over HTTPS. It checks the download against the site's SHA-256, rejects older builds and tests the program before replacing your copy. The checksum detects damage. It is not a separate publisher signature.

Run `pib --build` to see the build number and platform. To undo an update, close the reader and rename the adjacent `pib.previous` to `pib` (on Windows, `pib.exe.previous` to `pib.exe`). After a forced shutdown, check that no updater is running before moving aside a leftover `.update-lock` directory beside the program. Your saved place lives separately.

## Give it away

Unzip the [USB kit](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood-USB-kit.zip). On Windows someone double-clicks `Windows.cmd`, on a Mac `Mac.command`, and it's installed.

From a Mac or Linux computer, `give.sh` copies the kit to every drive you name, or installs `pib` on every server you can already reach over ssh:

```sh
./give.sh /media/usb1 /media/usb2
./give.sh pi@10.0.0.5 admin@server2
```

It only touches what you name. Please only name machines that are yours, or whose owner said yes.

`pib share` shows a QR code to the web page, right in the terminal. `pib serve` turns the computer you're on into a little Bible server: everyone on the same Wi-Fi scans the code it shows and reads in their browser, with no internet needed.

## A Bible in the air

A board that costs a few dollars and is about the size of your thumb can hold the whole Bible and give it away. Plug it into any phone charger and it makes an open Wi-Fi network called FREE BIBLE. Anyone who joins gets the whole Bible in their browser, with no internet anywhere.

**<https://baney75.github.io/power-in-the-blood/boards/>** has the steps for each board, and a sign to print and put beside it.

| You have | You do |
| --- | --- |
| ESP32, S2, S3, C3, C5, C6, H2, or ESP8266 (NodeMCU, D1 mini) | Plug it into a computer, open [this page](https://baney75.github.io/power-in-the-blood/esp32/) in Chrome or Edge, and press the button. |
| Raspberry Pi Pico, Pico W, Pico 2, Pico 2 W | Hold BOOTSEL while you plug it in, and drop [`bible.uf2`](https://baney75.github.io/power-in-the-blood/boards/bible.uf2) onto the drive that appears. It's one file for all four. |
| Raspberry Pi with Wi-Fi, Zero W to Pi 5, or a Debian or Ubuntu computer | Run the command below. |

```sh
curl -fsSL https://baney75.github.io/power-in-the-blood/pi.sh | sudo sh
```

![The page that writes the board, partway through](assets/esp32.png)

- **USB:** every Pico is also a USB drive with the Bible on it, and so are the ESP32-S2 and S3 on boards with a USB plug wired to the chip. A plain Pico has no wireless, so that's how you use it.
- **Bluetooth:** the ESP32s that have it, and the Pico W and Pico 2 W, answer over Bluetooth too. Open the [Bluetooth reader](https://baney75.github.io/power-in-the-blood/bluetooth/) in Chrome or Edge. iPhones don't let web pages use Bluetooth, so on those use the Wi-Fi.
- **On a Pi**, visitors can reach the Bible and nothing else, so your own network stays private. `sudo free-bible-off` undoes all of it.

If you'd rather build it yourself, the Arduino sketch is `arduino/power/power.ino` in [`power-small-chips.zip`](https://baney75.github.io/power-in-the-blood/get/power-small-chips.zip), with the Pico program in `pico/`.

## The whole Bible on one page

<img src="assets/page.jpg" alt="A sheet of paper covered in fine black dots, with a big red cross in the dots" width="380">

I wanted the Bible in a QR code. The biggest QR code holds 3 KB, though, and it would take more than 230 of them. So this has its own kind of code: one side of one sheet of paper holds all 66 books, with the headings, footnotes and red letters.

1. Print [Letter](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-letter.pdf) or [A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-a4.pdf) at actual size, on a laser printer with 600 dpi or more.
2. Scan the small square code at the top. It opens the [reader](https://baney75.github.io/power-in-the-blood/page/).
3. Take six to nine close photos of the dots, or slide the live camera over them.

The words come off the paper. The reader has no Bible in it, and once it's open it needs no internet. The phone keeps the text, and it can make a new page to print for the next person.

| Page | Good for |
| --- | --- |
| [No internet](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-no-internet-letter.pdf) ([A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-no-internet-a4.pdf)) | A phone that has never been online. The Bible is on the front and the reader is on the back. |
| [Both sides](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-two-sides-letter.pdf) ([A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-two-sides-a4.pdf)) | The one to try first. More than half of it is there for repairs. |
| [One side](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-letter.pdf) ([A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-a4.pdf)) | A sharp printer and a good phone. |
| [Red cross](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-red-cross-letter.pdf) ([A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-red-cross-a4.pdf)) | The same, with a big cross in the dots. For color laser printers. |
| [Big dots](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-big-dots-letter.pdf) ([A4](https://baney75.github.io/power-in-the-blood/page/the-whole-bible-big-dots-a4.pdf)) | An ordinary printer and an old phone. Six pages, two photos each, and one page can go missing. |

**With no internet at all.** Print the "no internet" page on both sides of one sheet. The big square code on the back isn't a link. It holds a tiny program, so you copy its text, paste it into the browser's address bar, and photograph the big dots under it. Those hold the reader, which opens by itself. Then turn the page over and photograph the Bible. Tap **Give** to save the whole Bible and reader in one HTML file under 1 MB. Open that file in a browser and choose **Give > Print a sheet** to make another offline copy. Choose Letter or A4 and print both sides at 100% on a 600 dpi laser printer.

**On iPhone, with only the printed sheet** (experimental)

1. Scan the large QR on the back. If Camera offers Copy, copy the entire text. Otherwise, open Shortcuts, tap **+**, and add **Scan QR/Bar Code** followed by **Copy to Clipboard**. Tap Play and scan the large QR. You can create this shortcut on the phone without downloading one.
2. Paste the text starting with `data:text/html,` into Safari's address bar and tap **Go**. On Android, paste it into Chrome. If the browser searches instead, stop and check the copied text. The code runs a program, so use a sheet from a source you trust.
3. Choose one or two sharp close-ups of the big dots. When the reader opens, turn the paper over and take 6 to 9 overlapping photos of the small dots. Use **Give** to save a copy before closing the tab. Choose **Save plain text** for a copy you can read without running the HTML reader. A temporary page may lose the scan when you close it.

The offline reader has been tested in WebKit with images rendered from the PDFs. A physical iPhone, QR capture, pasting into Safari and reopening saved HTML from Files still need a real-device test. This path needs a browser that accepts the full address and supports image selection, WebAssembly and DecompressionStream.

**If a web address gets blocked.** The reader doesn't depend on this site:

- It's also [one small file](https://baney75.github.io/power-in-the-blood/page/reader.html). Pass it from phone to phone, and on Android and computers it opens with no internet and no website.
- That file works from any web host. Fork this repository and turn on GitHub Pages, or upload the file anywhere.
- For a link edition, you choose the address its square code opens, and a reader at a new address fills in its own. The dots stay the same, so old pages work with every reader.

Nobody can promise that something can't be blocked. This just means there's no single place to block. In a country where having a Bible is dangerous, please think first about the person carrying the paper. The tiny file and the page contact no website when you read them, but the phone keeps the file, the photos and the opened text, and anyone who searches it can find them.

How the dots work is in [`sheet/README.md`](sheet/README.md).

## A Bible on a floppy

The whole Bible fits on one 1.44 MB floppy disk, with 300 KB left over. [`power-floppy.img`](https://baney75.github.io/power-in-the-blood/get/power-floppy.img) starts a PC by itself. There's no Windows, no DOS and no hard drive involved, just the Bible, in the same colors as everywhere else. It needs a 386 or newer, 8 MB of memory and a VGA screen. Be patient with the first search on a PC that old.

![The Bible running straight from a floppy disk, with no operating system](assets/floppy.png)

Write it to a floppy, or to a USB drive with Raspberry Pi Imager or Rufus. That erases whatever was on the disk, so check which one you picked. It starts on PCs with a BIOS, which is most of them up to about 2012. Newer ones need "legacy boot" turned on, if they still have it. To try it without a disk:

```sh
qemu-system-i386 -fda power-floppy.img
```

## A Bible on a toaster

The English reader in [`power-small-chips.zip`](https://baney75.github.io/power-in-the-blood/get/power-small-chips.zip) runs without an operating system. It needs a programmable controller, a text display and two buttons. Budget 1.6 MB of flash and 2 KB of RAM for the reader without search. The display driver needs its own space.

```
+--------------------+
|was the Word, and   |
|the Word was with   |
|God, and the Word   |
|was God. 2 He was   |
+--------------------+
```

`bare-arm/` is an example for an emulated ARM Cortex-M3. Space turns a page, **b** goes back and **n** skips to the next book. For a different display, set `COLS` and `ROWS` on both files, for example `-DCOLS=16 -DROWS=2`. Long names continue on the next row. The two buttons still work as before. A driver can also return `-1` for a long press to go back.

To test on a computer, run `./build.sh micro` and `python3 micro/check_display.py`. The test reads all 1,189 chapters on simulated 8 by 1, 16 by 2 and 20 by 4 displays and compares every non-space character in order. A retail appliance needs compatible hardware and its own display and button drivers. The example controls only the emulated display and buttons.

`power.c` is plain C89 with no files and no malloc. Searching the Bible on a chip takes 10 KB of memory more.

## How it's so small

The text, headings, cross-references and footnotes come to 890 KB. They're stored as a list of the words and phrases the Bible uses, then packed with a model that guesses each word from the ones before it. Any chapter unpacks by itself in about 25 millionths of a second, so nothing has to be loaded first.

On the machine I build on, `pib john 3:16` takes about 7 ms from start to finish and a search of the whole Bible about 40 ms.

## What's been tested, and what hasn't

The packed text was compared with the publisher's files: all 1,189 chapters, 31,086 verses, 4,854 footnotes and every red-letter passage, with no differences. The EPUB, PDF, web page and small-chip version were then compared with the program, character by character.

The Linux programs for all eleven kinds of processor each printed the whole Bible, most of them in an emulator, and the output was identical. The 64-bit Windows program passed the same check under Wine. The ESP32 version booted and answered in Espressif's emulator, its web pages were tested on a PC, and the one-button page wrote and verified an emulated ESP32. For the ESP8266 and ESP32-H2, which have no emulator, the page wrote to a stand-in that speaks their loading protocol. The Pico file ran in an emulated Pico as a USB drive, and its files were read back. The Raspberry Pi hotspot was tested on a virtual network, with a stand-in for the Wi-Fi radio. The Bluetooth reader was tested with a pretend board. The floppy was started in an emulated 486 with 8 MB of memory, as a floppy, a hard drive and a USB drive, and the toaster version ran on an emulated Cortex-M3 with 2 KB of memory.

The page of dots was read from simulated photos, with blur, tilt, noise, spread ink, a torn corner and a coffee stain, and from a simulated camera. The text that came off it matched the program's word for word. The no-internet page made the whole trip the same way: a standard QR reader read the code from a simulated photo, and Chromium, at phone size with the network off, went from there to the open Bible.

Not tried yet on the real thing: a page from a real printer read by a real phone, a Mac, FreeBSD, 32-bit and ARM Windows, a physical iPhone, Kindle or Kobo, any physical board with its Wi-Fi or Bluetooth on, a Pico 2, a real Raspberry Pi, a real old PC, a router, and any actual toaster. Those are built and should work. If you try one, please [tell me how it went](https://github.com/baney75/power-in-the-blood/issues).

## About the text

It's the Berean Standard Bible, from the publisher's own files, unchanged. The translation was [dedicated to the public domain](https://berean.bible/terms.htm), and I'm grateful to the people who did that. Thank you to Bible Hub, Discovery Bible, OpenBible.com and the Berean Bible Translation Committee.

Red marks what the publisher marks as the words of Christ, in the Gospels, Acts, Corinthians, Hebrews and Revelation. The publisher doesn't mark where God speaks in the Old Testament, so neither does this. I didn't want a program guessing at that.

This is a separate project, not made or endorsed by the translation's publishers.

## Build it

You need Blood 0.0.22, wabt, binaryen, lld, Zig, Node, Python 3, and on Linux musl-dev. Then:

```sh
./build.sh
```

`power/` is the program itself, all of it in Blood. `native/` runs it on 64-bit Linux and `wasm/` everywhere else, through a small C layer in `host/`. `floppy/` starts a bare PC, and `micro/` is for small chips. `sheet/` is the page of dots. `press/` makes the EPUB, PDF and web page, and `pack/` turns the publisher's files into the packed text.

The code is in the [public domain](LICENSE). `host/rt` comes from [wabt](https://github.com/WebAssembly/wabt) and keeps its Apache 2.0 license, and so does `web/esp32/esptool.js`, which is [Espressif's](https://github.com/espressif/esptool-js). The Pico file also contains the Pico SDK, lwIP, TinyUSB, the CYW43 driver and BTstack, under their own licenses. BTstack and the CYW43 driver may be used freely on Raspberry Pi's chips, which is what this is for.

"Freely you have received; freely give." Matthew 10:8

## Host a copy on GitHub Pages

Build from a reviewed commit with the dependencies above. Run
`./build.sh wasm`, then `python3 web/export.py`. Extract `build/bible-site.zip`
into the root of a clean publishing branch. In Settings > Pages select that
branch and its root folder. Keep `.nojekyll` and use HTTPS. The same files work
under a project path on a static host. Serve JavaScript and WebAssembly with
their usual MIME types. No database or account is needed to read it.

Keep the publishing branch protected. Publish each new build together and keep
the previous archive for rollback. Avoid HTML rewriting or third-party scripts.
Share links use the mirror's address. The optional USB kit, board firmware and
installer links still use the project's public downloads.

While a saved page is visible and online, it checks for updates about every
30 minutes and again when due after reconnecting. The browser checks the worker
over HTTPS. The worker verifies each offline file against that release's SHA-256
list before switching, including the readers you chose to keep. Close the old
tabs to start using the new release. An interrupted update leaves the working
copy in place. A compromised publisher could replace the worker and list
together. Keep a separate downloaded HTML copy in case the browser clears storage.

### Send a Bible by screen

Select the editions you need and choose **Keep offline** before leaving the
network. On the sending phone, choose **Send by screen** and pick one edition.
The setup steps follow that edition's language. Use only a trusted sender.
The first QR contains executable reader code. Some camera and browser
combinations refuse to copy or open a data address.

1. Copy the QR text into the receiving browser's address bar and open it.
2. Photograph each reader panel. Choose all the photos in the starter.
3. Start a close, steady video on the receiver. Play the Bible panels on the
   sender. Import the recording into the reader. Repeat missing parts or add
   still photos. Slow mode holds each panel longer.

Most screens show six reader panels and 48 Bible panels in about 19 seconds of playback.
Small displays use 15 reader panels and 182 Bible panels (73 seconds). Scanning, decoding and retries
take longer. The reader samples the first ten minutes of each clip. Keep a
downloaded copy after opening. This is an experimental, visible transfer.

### Send a reader by sound

Both devices need the same saved version of this site. Choose the same edition
and check that the short # codes match. The receiver needs only the site and its catalogue. The sender also
needs the saved reader. Choose **Sound** and select **Receive** on the receiving
phone. On the other, choose **Prepare to send**, then **Play tones**. Use a
speaker at low volume, without headphones. Leave both screens awake and keep
the pages visible. Stop or close the dialog to release the microphone.

One pass takes about 15 to 16 minutes. Keep listening if packets are missing.
Enter the receiver's first missing packet number on the sender and play again.
After the full file passes the local SHA-256 check, tap **Save verified reader**.
There is no automatic upload or launch. Anyone nearby may hear or record it.
The modem has passed simulated and Web Audio loopback tests. Actual speakers,
microphones, browser audio processing and background noise can prevent reception.

### Adjust the reading view

Choose **Read the Bible**. Allow about a minute to unpack the text on first
open. Tap the passage at the top to change books, choose one of five text
sizes or turn on **Quiet reading**. Quiet reading hides verse numbers and
footnote marks. Tap it again to bring them back. The circular arrow resets
the reading settings. The reader remembers them when local storage works.

For the English terminal and its keyboard shortcuts, choose **Downloads**
and then **Open terminal reader**.

### Study a verse offline

On the site, select the editions you want and choose **Keep offline**. Open
**Study** and search for `John 3:16`. Choose another edition to see the same
verse number. Numbering sometimes differs. Follow a related passage and use
the back arrow to return. Choose **Read chapter** and tap any verse number
to study it.

Search for words in the translation or try `G25`, `agapao` or `ἀγαπάω`.
The [study data](web/study/README.md) include 18 original-language notes
and 29,320 selected links. The saved site carries these separately so the
paper and standalone readers stay small. Both still support word search.

### Print a Scripture poster

Open a passage such as `John 3:16`. Tap **Share**, then **Print a poster**.
In Study, you can also tap a verse number and choose **Print a poster**.
Choose the first and last verse, or **Chapter** for the whole chapter.
The poster uses the words and book names of the edition you opened.

Choose **Landscape**, **ASCII**, or **Text**. The circular arrow draws a
new scene without moving the words. Tap **Print** and choose a printer or
Save as PDF if your device offers it. Use portrait orientation and turn off
browser headers and footers. Long passages can take several pages.
Everything works in the downloaded reader without a connection.

To scan a different paper Bible, open **Share** and choose **Scan another page**.

Choose **Card 4x6** for portrait 4 × 6 inch stock. Set the printer to that
paper size and actual size. Choose **Black & white** to use gray tones
and black type. For a post, choose **Image PNG** and tap **↓ PNG**.
This saves a 1080 × 1350 picture on the device. Nothing is posted.
If the words won't fit, select a shorter range or switch to **Poster**.
Long chapters print with verse numbers and line breaks.

### What a copy contains

**Save file** and **Share file** rebuild a clean copy from the packaged
reader and Bible. The terminal uses its original code and layout. Reading
position, searches, device settings and the current browser address stay
out of these files. Screen and sound transfers use the published edition.
A link QR points to the public site and includes the selected edition IDs.
Use the offline sheet if the recipient has no connection.

The words, reference and edition are visible in poster images. Browser
printing can add a date, a file path or URL. Turn off headers and footers
and check the preview. A browser may add PDF metadata. Messaging apps,
printers, and social networks can record information outside this reader.

Choose **Text only** for the passage, reference and translation with no
frame or illustration. Combine it with **Black & white** for black type
on white paper. For a short psalm, the text-only print separates the verses
and keeps the poetry lines together.
