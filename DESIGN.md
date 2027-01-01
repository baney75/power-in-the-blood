# Power in the Blood Design System

Declarative tokens and constraints for the web surfaces (`web/home.html`, `web/page/reading.html`, `web/boards/`, `web/esp32/`, `web/bluetooth/`, `web/lite.mjs`, `web/theme.html`).

## Visual Character

Warm linen paper, dark obsidian ink, crimson cross.

## Palette

### Dark (default)
- Canvas (`--paper`, `--bg`): `#101111`
- Primary ink (`--ink`, `--fg`): `#f6f2e8`
- Muted ink (`--muted`, `--dim`): `#b6b5ad`
- Hairline rule (`--rule`, `--line`): `#323431`
- Accent (`--red`, `--deep`): `#ff6258`
- Focus gold (`--gold`): `#ffc483`
- Ready status: `#92d6a4`

### Light (warm linen)
- Canvas (`--paper`, `--bg`): `#fffaf0`
- Primary ink (`--ink`, `--fg`): `#1f1914`
- Muted ink (`--muted`, `--dim`): `#5c5247`
- Hairline rule (`--rule`, `--line`): `#d6cab6`
- Accent (`--red`, `--deep`): `#b52019`
- Focus gold (`--gold`): `#80550b`
- Ready status: `#295d35`

## Typography

Two families maximum across any view (zero external font requests):
- Display and Scripture reading: `Charter, Georgia, serif`
- Interface, controls, and metadata: `system-ui, -apple-system, sans-serif` with `font-variant-numeric: tabular-nums`
- Body copy: `16px` (`line-height: 1.5`), reading prose `20px–22px` (`line-height: 1.62`, `1.85` for CJK), max measure `56–65ch`
- Minimum text size: `13px` everywhere (`16px` on all mobile form inputs and selects to prevent iOS zoom)

## Spacing & Radii

- Strict `4px` spacing grid: `0, 4, 8, 12, 16, 24, 32, 40, 48, 64`
- Radii (max 3): `8px` controls and inputs, `12px` visual frames and dialogs, `999px` circles
- Zero nested cards, zero background gradients, zero emoji icons (inline SVG only)
- One filled crimson primary CTA per view; secondary actions use 1px outlines or plain links
- Minimum touch target: `44x44px` on primary controls and nav links, `>= 24x24px` on checkboxes and inline controls

## Low-Bandwidth & Legacy Resilience

- Zero external requests (no CDN fonts, scripts, or analytics)
- First 8–16 KiB renders readable Scripture immediately
- `navigator.connection.saveData` and `2g`/`slow-2g` defer background precaching until user confirmation and surface direct ~18 KB script-free `lite/` pages
- Runtime browser scripts use ES2017 syntax only (no `?.`, `??`, `||=`, `&&=`, or `.replaceAll()`) and degrade `<dialog>` safely when `.showModal` is unavailable
- Request `navigator.storage.persist()` after verified offline save
