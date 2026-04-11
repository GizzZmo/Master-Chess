# Using with Chess GUIs

Master-Chess is a fully compliant UCI engine and works with any GUI that supports the Universal Chess Interface protocol. This page explains how to register the engine in the most popular free GUIs.

---

## Table of Contents

- [Arena Chess GUI](#arena-chess-gui)
- [CuteChess](#cutechess)
- [Scid vs. PC](#scid-vs-pc)
- [BanksiaGUI](#banksiagui)
- [En Croissant](#en-croissant)
- [Lichess (lichess-bot)](#lichess-lichess-bot)
- [Custom / Programmatic Use](#custom--programmatic-use)

---

## Arena Chess GUI

[Arena](http://www.playwitharena.de/) is a popular free Windows/Linux GUI.

1. Start Arena.
2. Go to **Engines → Manage**.
3. Click **New** (the wrench icon).
4. In the *Engine Path* field, browse to `build/master-chess` (or `master-chess.exe` on Windows).
5. Set *Engine Type* to **UCI**.
6. Click **OK** and close the dialog.
7. Select the engine from the engine list — it will appear as **MasterChess (Michael Defense)**.
8. To configure hash size or other options, right-click the engine and choose **UCI Options**.

---

## CuteChess

[CuteChess](https://cutechess.com/) runs on Linux, macOS, and Windows and is widely used for engine tournaments.

### Adding the engine

1. Open CuteChess.
2. Go to **Tools → Settings → Engines**.
3. Click the **+** button.
4. Fill in:
   - **Name**: `MasterChess`
   - **Command**: path to `master-chess` binary
   - **Protocol**: `UCI`
5. Click **OK**.

### Running a match

- **Tools → New Game** → choose Master-Chess as one of the engines.
- For automated gauntlets use `cutechess-cli`:

```bash
cutechess-cli \
  -engine cmd=./build/master-chess name="MasterChess" \
  -engine cmd=stockfish name="Stockfish" \
  -each proto=uci tc=10+0.1 \
  -games 100 -concurrency 2 -pgnout results.pgn
```

---

## Scid vs. PC

[Scid vs. PC](http://scidvspc.sourceforge.net/) is a cross-platform database and analysis tool.

1. Open Scid vs. PC.
2. Go to **Tools → Analysis Engines**.
3. Click **New**.
4. Set:
   - **Name**: `MasterChess`
   - **Command**: full path to the `master-chess` binary
   - **Protocol**: `UCI`
5. Click **OK**.
6. To start analysis, open a game, then go to **Tools → Start Engine** (or press `Ctrl+F2`).

---

## BanksiaGUI

[BanksiaGUI](https://banksiagui.com/) is a modern cross-platform chess GUI.

1. Launch BanksiaGUI.
2. Go to **Engine → Engine Management**.
3. Click **Add**.
4. Browse to the `master-chess` binary.
5. BanksiaGUI auto-detects the UCI protocol.
6. The engine is now available for games and analysis.

---

## En Croissant

[En Croissant](https://encroissant.org/) is an open-source chess GUI with a modern interface.

1. Open En Croissant and go to **Engines**.
2. Click **Add Engine**.
3. Choose **Local Engine** and browse to the `master-chess` binary.
4. En Croissant auto-detects UCI.
5. Open a board and select MasterChess from the engine panel to start analysis.

---

## Lichess (lichess-bot)

To run Master-Chess as a bot on Lichess, use the [lichess-bot](https://github.com/lichess-bot-devs/lichess-bot) bridge.

### Prerequisites

- A Lichess account with **bot** status (upgrade via the Lichess API — irreversible for regular accounts; use a dedicated bot account).
- Python ≥ 3.7.
- A Lichess API token with `bot:play` scope.

### Setup

```bash
# Clone the lichess-bot bridge
git clone https://github.com/lichess-bot-devs/lichess-bot.git
cd lichess-bot

# Install dependencies
pip install -r requirements.txt

# Edit config.yml
cp config.yml.default config.yml
```

In `config.yml`, set:

```yaml
token: "your_lichess_api_token"

engine:
  dir: "/path/to/Master-Chess/build"
  name: "master-chess"
  protocol: "uci"
  uci_options:
    Hash: 128
    Threads: 1
```

Start the bot:

```bash
python lichess-bot.py
```

The bot will now accept and play challenges on Lichess.

---

## Custom / Programmatic Use

Master-Chess can be driven by any program that can spawn a subprocess and communicate over stdin/stdout. Example in Python:

```python
import subprocess

engine = subprocess.Popen(
    ["./build/master-chess"],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    text=True,
    bufsize=1,
)

def send(cmd: str):
    engine.stdin.write(cmd + "\n")
    engine.stdin.flush()

def recv_until(keyword: str) -> list[str]:
    lines = []
    while True:
        line = engine.stdout.readline().rstrip()
        lines.append(line)
        if line.startswith(keyword):
            return lines

send("uci")
recv_until("uciok")

send("isready")
recv_until("readyok")

send("position startpos")
send("go depth 8")

for line in recv_until("bestmove"):
    print(line)

send("quit")
engine.wait()
```

---

*Next: [Engine Configuration](Engine-Configuration.md)*
