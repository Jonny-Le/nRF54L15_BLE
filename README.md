
# nRF54L15 BLE Demo (Zephyr) — VS Code Ready

This is a minimal, **production‑style** Zephyr application for **nRF54L15** showing a BLE Peripheral with a **Custom GATT Service**:
- Control Point (Write + Indicate ACK)
- Data RX (Write Without Response)
- Data TX (Notify)
- Config (Read/Write)
- FW Version (Read)

It uses Zephyr logging and persists bonds/config via Zephyr **settings**.

## Requirements
- Zephyr or Nordic nRF Connect SDK installed and environment set (`west`, `zephyr`, toolchain).
- Board name assumed: `nrf54l15dk_nrf54l15`. If your board name differs, edit `.vscode/tasks.json` (or pass `-b <your_board>`).

## Build & Flash (CLI)
```bash
# from project root
west build -b nrf54l15dk_nrf54l15 -d build .
west flash -d build
```

## VS Code
- Open this folder in VS Code.
- The provided **Tasks** run `west build`/`flash` for you.
- After the first build, IntelliSense consumes `build/compile_commands.json`.

### Tasks
- **West: Build (Debug)** – builds with default board (`nrf54l15dk_nrf54l15`).
- **West: Flash** – flashes the built image.
- **West: Clean** – removes `build/`.

You can change the default board via the **input** prompt or edit `.vscode/tasks.json`.

## Notes
- If you prefer Nordic's SoftDevice Controller (SDC), you can enable it with the `overlay-sdc.conf` file:
  ```bash
  west build -b nrf54l15dk_nrf54l15 -d build . -- -DOVERLAY_CONFIG=overlay-sdc.conf
  ```
- The TX notifications are sent periodically (1 Hz) **only if** the client enabled CCCD for TX.
- ACK for Control commands uses **Indication** (reliable).
