# Power in the Blood

The whole Bible, small enough to give to anything with a screen.

I wanted a Bible you could hand to anyone, on whatever they already own, and have it work with no account, no app store and no internet. So this is the complete Berean Standard Bible, written in [Blood](https://github.com/anomalyco/blood), in one program of about 1.5 MB. The words of Christ are in red. On a screen with no color, they're in bold.

It's free, and so is the text. Copy it, sell it, put it on a thousand USB sticks. You don't need to ask.

> For God so loved the world that He gave His one and only Son, that everyone who believes in Him shall not perish but have eternal life. John 3:16

## Get it

**Phone, tablet, school or work computer, anything locked down.** Open <https://baney75.github.io/power-in-the-blood/>. After the first visit it works offline. "Add to Home Screen" makes it an app.

**Mac, Linux, FreeBSD, Raspberry Pi, Android with Termux**

```sh
curl -fsSL https://baney75.github.io/power-in-the-blood/install.sh | sh
```

**Windows**, in PowerShell

```powershell
irm https://baney75.github.io/power-in-the-blood/install.ps1 | iex
```

Then type `power`.

**A file to keep or pass on**, from the [latest release](https://github.com/baney75/power-in-the-blood/releases/latest):

| File | Good for |
| --- | --- |
| [Web page](https://github.com/baney75/power-in-the-blood/releases/latest/download/Power-in-the-Blood.html), 1.6 MB | The full reader in one file. Email it, put it on a stick, open it in a browser. |
| [EPUB](https://baney75.github.io/power-in-the-blood/bible.epub), 1.7 MB | AirDrop it to an iPhone or iPad and it opens in Books. Also Kobo, and Kindle through Send to Kindle. |
| [PDF](https://baney75.github.io/power-in-the-blood/bible.pdf), 3.7 MB | Anything that opens a PDF, or a printer. Every chapter is in the outline. |
| [Web page with no scripts](https://baney75.github.io/power-in-the-blood/bible.html), 5.9 MB | Browsers where JavaScript is blocked, and file previews. |
| [USB kit](https://github.com/baney75/power-in-the-blood/releases/latest/download/Power-in-the-Blood-USB-kit.zip) | Everything on one stick, with installers that need no internet. |

The programs aren't signed, because certificates cost money every year. If you download one in a browser, Windows may say it "protected your PC" (choose More info, then Run anyway) and a Mac may refuse to open it (right-click, then Open, or allow it in System Settings under Privacy & Security).

## Read

```
power                       open the reader where you left off
power john 3:16             print a verse, or a range such as 3:16-18
power find living water     search every verse
power topics afraid         passages for someone who is afraid
power verse                 a verse for right now
power share                 give it to someone else
```

In the reader, arrows and space move, `n` and `p` turn chapters, `/` finds a place or words, `b` lists the books, and `?` shows the rest. A mouse or a finger works too.

## Give it away

Unzip the [USB kit](https://github.com/baney75/power-in-the-blood/releases/latest/download/Power-in-the-Blood-USB-kit.zip). On Windows someone double-clicks `Windows.cmd`, on a Mac `Mac.command`, and it's installed.

From a Mac or Linux computer, `give.sh` copies the kit to every drive you name, or installs `power` on every server you can already reach over ssh:

```sh
./give.sh /media/usb1 /media/usb2
./give.sh pi@10.0.0.5 admin@server2
```

It only touches what you name. Please only name machines that are yours, or whose owner said yes.

`power share` shows a QR code to the web page, right in the terminal.

## A Bible in the air

An ESP32 board costs a few dollars and is about the size of your thumb. With this on it, plug it into any phone charger and it makes an open Wi-Fi network called FREE BIBLE. Anyone who joins gets the whole Bible in their browser, with no internet anywhere.

Get `power-small-chips.zip` from the release, open `esp32/power/power.ino` in the Arduino IDE, choose the "Huge APP" partition scheme, and upload. It needs 4 MB of flash.

For anything else, `power.c` in the same zip is plain C89. It needs about 1.6 MB of storage and 10 KB of memory, or less than 1 KB without search. That's within reach of a graphing calculator you can program in C, or a microwave with an ambitious owner. You'd supply the screen and the keys.

## How it's so small

The text, headings, cross-references and footnotes come to 890 KB. They're stored as a list of the words and phrases the Bible uses, then packed with a model that guesses each word from the ones before it. Any chapter unpacks by itself in about 25 millionths of a second, so nothing has to be loaded first.

On the machine I build on, `power john 3:16` takes about 7 ms from start to finish and a search of the whole Bible about 40 ms.

## What's been tested, and what hasn't

The packed text was compared with the publisher's files: all 1,189 chapters, 31,086 verses, 4,854 footnotes and every red-letter passage, with no differences. The EPUB, PDF, web page and small-chip version were then compared with the program, character by character.

The Linux programs for all seven processors each printed the whole Bible, some of them in an emulator, and the output was identical. The 64-bit Windows program passed the same check under Wine. The ESP32 version booted and answered in Espressif's emulator, and its web pages were tested on a PC.

Not tried yet on the real thing: a Mac, FreeBSD, 32-bit and ARM Windows, a physical iPhone, Kindle or Kobo, and a physical ESP32 with its Wi-Fi on. Those are built and should work. If you try one, please [tell me how it went](https://github.com/baney75/power-in-the-blood/issues).

## About the text

It's the Berean Standard Bible, from the publisher's own files, unchanged. The translation was [dedicated to the public domain](https://berean.bible/terms.htm), and I'm grateful to the people who did that. Thank you to Bible Hub, Discovery Bible, OpenBible.com and the Berean Bible Translation Committee.

Red marks what the publisher marks as the words of Christ, in the Gospels, Acts, Corinthians, Hebrews and Revelation. The publisher doesn't mark where God speaks in the Old Testament, so neither does this. I didn't want a program guessing at that.

This is a separate project, not made or endorsed by the translation's publishers.

## Build it

You need Blood 0.0.22, wabt, binaryen, Zig, and on Linux musl-dev. Then:

```sh
./build.sh
```

`power/` is the program itself, all of it in Blood. `native/` runs it on 64-bit Linux and `wasm/` everywhere else, through a small C layer in `host/`. `press/` makes the EPUB, PDF and web page, and `pack/` turns the publisher's files into the packed text.

The code is in the [public domain](LICENSE). `host/rt` comes from [wabt](https://github.com/WebAssembly/wabt) and keeps its Apache 2.0 license.

"Freely you have received; freely give." Matthew 10:8
