A calm, precision-engineered desktop and mobile-responsive audio/video format converter workbench named Format2Others, combining Dieter Rams industrial restraint with modern macOS creative studio clarity.

**DESIGN SYSTEM (REQUIRED):**
- Reference: `DESIGN.md` at repository root
- Platform: Desktop-first native workstation (>= 900px split view) collapsing cleanly to single-column mobile (< 900px) with >= 44px touch targets
- Theme: Architectural Alabaster Light (default) with Warm Obsidian Dark mode
- Left Tray Background: Warm Stone Tray (#F2F0EB)
- Primary Inspector Surface: Architectural White (#FFFFFF) divided by 1px Whisper Dividers (#E6E3DC) without nested card boxes
- Primary Text: Charcoal Ink (#18181B)
- Secondary Text: Muted Slate (#6E6B65)
- Single Calibrated Accent: Calibrated Cobalt (#2D5DA1, saturation 56%) for primary CTA, active format border, slider fill, and focus rings
- Semantic Lossless Accent: Quiet Sage Ink (#2C6E52) on Sage Whisper (#EFF7F3) exclusively for Smart Remux lossless indicators
- Typography: Noto Sans CJK SC for UI headings/body; DejaVu Sans Mono / JetBrains Mono strictly for resolutions, durations, bitrates, file sizes, CRF values, and speed telemetry
- Strict Bans: Zero emojis, zero decorative Unicode symbols, no app icon inside the main header bar, no pure #000000 black, no neon glows, no nested card-in-card clutter

**Page Structure:**
1. **Top Header Bar:** Pure typographic title ("Format2Others" with subtle engine subtitle, zero icon badge) on the left; centered sliding pill segmented switcher ("视频转格式" / "音频转格式" / "视频提取音频"); right-aligned minimalist concurrency stepper and hairline vector theme toggle.
2. **Left Queue Workbench Tray (44% width):** Whole-pane drag-and-drop import zone with composed empty onboarding state; populated list of elevated media cards displaying 68x48 rounded video first-frame thumbnails (with monospace duration corner tag) or drawn audio waveform tiles, monospace media telemetry, predicted output filename and estimated size, and quiet Smart Remux badge.
3. **Right Architectural Inspector Sheet (56% width):** Single continuous white sheet with top 3-tab segmented switcher ("快捷转换" / "剪辑与画质" / "封面与标签"). Tab 1 fits in one viewport with target format grid, transparent execution strategy strip (explaining Smart Remux status or exact re-encode reason with one-click restore), 2x2 scenario presets with batch sync, and save-to-source-folder toggle separated strictly by 1px hairlines.
4. **Bottom Action Dock:** Full-width 3px global progress hairline along top edge, monospace queue summary on the left, and a single Calibrated Cobalt primary CTA pill ("开始转换 · N 项") with tactile push feedback and floating toast notifications above the right corner.
