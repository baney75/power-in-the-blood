/* How the pages look, in the downloaded file and the ones a board serves. */
#define LOOK \
  "body{max-width:36em;margin:0 auto;padding:1em;font:1.1em/1.55 Georgia,serif;color:#1a1a1a;background:#fbfaf7}" \
  "h1,h2,.c,nav{text-align:center}h3{font-size:1em;margin:1.4em 0 .2em}h4{font-weight:normal;font-style:italic;margin:1em 0 .2em}" \
  "p{margin:0 0 .6em}.q{margin:0 0 0 2.5em;text-indent:-1.5em}.u{margin:0 0 0 3.5em;text-indent:-1.5em}.r{color:#777;font-size:.85em}" \
  "sup{font-size:.65em;color:#8a6a34;margin-right:.2em;line-height:0}.w{color:#c4161c;font-weight:normal}" \
  "a{color:inherit}nav a{display:inline-block;padding:.5em .6em;text-decoration:none}hr{border:0;border-top:1px solid #8884;margin:1em 0}" \
  ".k{display:block;margin:1em auto;padding:.8em;max-width:18em;border-radius:.6em;background:#b3151b;color:#fff;text-decoration:none}" \
  "input{font:inherit;padding:.4em;width:70%;box-sizing:border-box}button{font:inherit;padding:.4em .7em}" \
  "@media(prefers-color-scheme:dark){body{color:#ddd;background:#111}.w{color:#ff6b63}}@media(monochrome){.w{font-weight:bold}}"
#define PAGE \
  "<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>The Holy Bible</title><style>" LOOK
