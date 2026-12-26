# MFC client

See [B's UI handoff](../docs/队友B界面交付说明.md) for the implemented
features, remaining two-computer tests, and division of work. Partial
two-computer results are recorded in [the test log](../docs/双机联调记录.md).

Open `GomokuUI.vcxproj` in Visual Studio 2022 and build `Debug|x64` or
`Release|x64`. Install the **C++ MFC for latest v143 build tools (x86 & x64)**
individual component if Visual Studio reports MSB8041.

The UI project compiles the existing `core/Game.cpp`, `Protocol.cpp` and
`Session.cpp` directly. It deliberately excludes `demo/main.cpp` and
`tests/tests.cpp`. The console application remains buildable from the root
project and `build.bat`.

Run two GUI instances locally: create a room in the first, join `127.0.0.1`
in the second, then start from the black side. On two computers, join the
host's IPv4 address on a mutually reachable LAN. TCP port is 45678.

The interface polls `Session` every 40 ms. All game and network decisions
remain in `core`; the board never writes to `Game` directly. Replay copies
the move list after the game and does not change the live board.

The native MFC presentation is drawn with GDI: a pastel blue play area,
soft lavender control rail, and a warm board. Owner-drawn buttons use
blue, green, and pink tones with outlines, depth, hover lightening, and
pressed displacement. Layout and fonts respond to window resizing; the
board has no fixed maximum size. The coral dot marks the latest move in
both live play and replay. The board redraws when its position changes,
while the countdown and connection labels can update independently.
Fonts use layout-relative pixel heights to avoid clipping on high-DPI
screens. A finished game shows a six-second non-modal result notice and
plays a system notification sound without pausing network polling.
