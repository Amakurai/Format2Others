# Design System: Format2Others

## 1. Visual Theme & Atmosphere
A quiet, precision-engineered studio workbench inspired by Dieter Rams hardware and modern macOS creative tools. The atmosphere is tactile yet editorial — generous negative space, crisp 1px structural dividers instead of nested card boxes, monospace technical telemetry, and calm spring-weighted micro-interactions.

- **Density:** Daily App Balanced (5/10) — spacious breathing room on primary flows, crisp monospace precision on technical controls.
- **Variance:** Offset Asymmetric (5/10) — calm 44% warm-stone queue tray paired with a 56% uninterrupted white architectural inspector sheet.
- **Motion:** Fluid Tactile (6/10) — GPU-only `scale` and `opacity` feedback, spring-like sliding segments, and quiet perpetual pulse indicators on active encodes.

## 2. Color Palette & Roles

### Light Mode (Default — Architectural Alabaster)
- **Warm Stone Tray** (`#F2F0EB`) — Left queue workbench background surface.
- **Architectural White** (`#FFFFFF`) — Right uninterrupted inspector sheet and elevated queue cards.
- **Soft Paper Tint** (`#F8F7F4`) — Subtle input fields, unselected format tiles, and segmented tracks.
- **Hover Wash** (`#ECE9E2`) — Gentle interactive surface hover fill.
- **Whisper Divider** (`#E6E3DC`) — 1px structural horizontal and vertical section dividers (replacing nested card borders).
- **Hairline Strong** (`#D4D0C7`) — Input borders on hover and inactive switch tracks.
- **Charcoal Ink** (`#18181B`) — Primary headings, titles, active black-ink secondary pills (never `#000000`).
- **Muted Slate** (`#6E6B65`) — Secondary labels, helper descriptions, and inactive navigation text.
- **Subtle Pewter** (`#9C9890`) — Section kickers, placeholder text, and shortcut hints.
- **Calibrated Cobalt** (`#2D5DA1`, saturation 56%) — Single primary accent for primary CTA, active format focus ring, slider progress, active switches, and active selection accent.
- **Cobalt Whisper** (`#EEF3FA`) — Soft tonal tint behind active format selections and active mobile tabs.
- **Cobalt Hairline** (`#C5D6EE`) — Focus border for selected format tiles.
- **Quiet Sage Ink** (`#2C6E52`, saturation 43%) — Semantic text-only/tonal indicator exclusively for verified lossless Smart Remux and completion states.
- **Sage Whisper** (`#EFF7F3`) — Subtle tonal wash for lossless remux banner.
- **Muted Ochre** (`#9A6316`) & **Muted Crimson** (`#B9383A`) — Restrained warning and error semantics only.

### Dark Mode (Warm Obsidian — Zero Cold-Blue Cast)
- **Obsidian Canvas** (`#141413`) — Primary dark background surface.
- **Charcoal Tray** (`#1A1A18`) — Left queue tray surface.
- **Elevated Graphite** (`#20201E`) — Queue cards and primary inspector sheet.
- **Soft Graphite Fill** (`#292825`) — Inputs, chips, and segmented tracks.
- **Dark Hairline** (`#2E2D2A`) — 1px structural dividers.
- **Warm Ivory** (`#F2F0EB`) — Primary dark-mode text.
- **Muted Ash** (`#A39F96`) — Secondary dark-mode text.
- **Calibrated Cobalt Dark** (`#5C8FD6`, saturation 60%) — Singular dark-mode accent.

## 3. Typography Rules
- **UI Sans-Serif:** `Noto Sans CJK SC` (fallback: `SF Pro Display`, `PingFang SC`, `Segoe UI`) — Weight-driven hierarchy (`Bold` 16px title, `DemiBold` 13px section heads, `Regular` 12px body) with relaxed line-height (`1.4`).
- **Technical Monospace:** `DejaVu Sans Mono` (fallback: `JetBrains Mono`, `SF Mono`, `Noto Sans Mono CJK SC`) — Mandatory for all file sizes, bitrates, resolutions, durations, CRF numbers, percentages, speed multipliers (`480.3x`), ETAs, and keyboard shortcut badges.
- **Section Kickers:** 10px–11px `Medium` weight in Subtle Pewter (`#9C9890`), clean spacing, never noisy `LABEL // YEAR` formatting.
- **Banned Fonts:** `Inter`, `Times New Roman`, `Georgia`, `Garamond`, and all serif fonts in software UI.

## 4. Component Stylings
- **Header:** Pure typographic title (`Format2Others`) without an app-icon square in the main window chrome; centered macOS sliding segmented mode switcher; right-aligned minimal concurrency stepper and vector-icon theme toggle.
- **Queue Cards:** Crisp elevated white cards (`12px` radius) floating on Warm Stone Tray (`#F2F0EB`), featuring a `68×48` rounded video first-frame thumbnail (or drawn minimalist audio waveform), monospace duration chip, two clean metadata rows, and an inset `3px` vertical accent bar when selected.
- **Inspector Sheet (No Card-in-Card):** One seamless white architectural canvas divided strictly by `1px` Whisper Dividers (`#E6E3DC`) and `20px` vertical rhythm, segmented at the top into three focused workspaces (`快捷转换` / `剪辑与画质` / `封面与标签`).
- **Buttons:** Tactile push feedback (`scale: 0.97` on press via `OutCubic`), zero neon outer glow, single primary Calibrated Cobalt CTA in the bottom action dock.
- **Icons:** Custom 1.5px stroke minimalist geometric vector icons drawn cleanly via QML `Canvas` — zero emojis and zero decorative Unicode symbols.
- **Inputs & Sliders:** Label above input, helper caption below, `1px` hairline border transitioning smoothly to Calibrated Cobalt on focus; custom 4px hairline track sliders with crisp circular handles.
- **Empty State:** Composed onboarding canvas with geometric media vector emblem, three-step workflow pills, single primary import CTA, and keyboard shortcut hint.

## 5. Layout Principles
- **Desktop (>= 900px):** Asymmetric 44% / 56% split workbench separated by a crisp `1px` vertical divider — left warm-stone queue tray, right pure white inspector sheet. Zero horizontal scroll, zero overlapping text.
- **Mobile / Compact (< 900px):** Strict single-column collapse with bottom navigation bar (`>= 56px` height, every touch target `>= 44px`).
- **Progressive Disclosure:** 90% of daily format conversions fit comfortably inside Tab 1 (`快捷转换`) with zero scrolling required.

## 6. Motion & Interaction
- **GPU-Only Transforms:** Animate exclusively via `scale`, `opacity`, and `x` translation on sliding segment thumbs.
- **Spring-Weighted Feel:** `OutCubic` (160ms–200ms) for segmented slides and panel fades; `OutBack` micro-bounce on button press release.
- **Perpetual Micro-Loop:** Active encoding jobs display a calm pulsing status dot (`opacity 0.35 ↔ 1.0`, 1400ms sine cycle) alongside a smooth bottom progress hairline.
- **Keyboard First:** `Ctrl+O` import, `Ctrl+Enter` start conversion, `Delete` remove selected item, `Up`/`Down` navigate queue.

## 7. Anti-Patterns (Banned)
- No emojis or decorative Unicode symbols (`✦`, `☀`, `☾`, `☰`, `⚙`, `♪`) anywhere in the UI.
- No app icon box inside the main window top header (the custom squircle icon lives exclusively in OS window chrome / taskbar / desktop launcher).
- No pure black (`#000000`) and no oversaturated neon blue/purple/green gradients or glows.
- No nested card-inside-card border clutter in the right inspector.
- No fabricated metrics, placeholder names, or AI cliché copywriting.
- No `Inter` font or generic serif fonts.
