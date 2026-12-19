<div align="center">

# LAN Messenger

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg?style=for-the-badge)](LICENSE) [![macOS](https://img.shields.io/badge/mac%20os-%23000000.svg?style=for-the-badge&logo=apple&logoColor=F0F0F0&logoSize=auto)](https://github.com/lanmessenger/lanmessenger/releases/latest) [![Windows](https://img.shields.io/badge/Windows-blue?style=for-the-badge&logo=data:image/svg+xml;base64,PD94bWwgdmVyc2lvbj0iMS4wIiBlbmNvZGluZz0iVVRGLTgiIHN0YW5kYWxvbmU9Im5vIiA/Pgo8IURPQ1RZUEUgc3ZnIFBVQkxJQyAiLS8vVzNDLy9EVEQgU1ZHIDEuMS8vRU4iICJodHRwOi8vd3d3LnczLm9yZy9HcmFwaGljcy9TVkcvMS4xL0RURC9zdmcxMS5kdGQiPgo8c3ZnIHhtbG5zPSJodHRwOi8vd3d3LnczLm9yZy8yMDAwL3N2ZyIgeG1sbnM6eGxpbms9Imh0dHA6Ly93d3cudzMub3JnLzE5OTkveGxpbmsiIHZlcnNpb249IjEuMSIgd2lkdGg9IjQ4MiIgaGVpZ2h0PSI0ODIiIHZpZXdCb3g9IjAgMCA0ODIgNDgyIiB4bWw6c3BhY2U9InByZXNlcnZlIj4KPGRlc2M+Q3JlYXRlZCB3aXRoIEZhYnJpYy5qcyA2LjUuMzwvZGVzYz4KPGRlZnM+CjwvZGVmcz4KPGcgdHJhbnNmb3JtPSJtYXRyaXgoMC45OTc5IDAgMCAwLjk5NzkgMTE1LjI1NzUgMTE1LjI1NzUpIiBjbGlwLXBhdGg9InVybCgjQ0xJUFBBVEhfMCkiICA+CjxjbGlwUGF0aCBpZD0iQ0xJUFBBVEhfMCIgPgoJPHJlY3QgdHJhbnNmb3JtPSJtYXRyaXgoMSAwIDAgMSAxMjYgMTI2KSIgeD0iLTI0MSIgeT0iLTI0MSIgcng9IjMwIiByeT0iMzAiIHdpZHRoPSI0ODIiIGhlaWdodD0iNDgyIiAvPgo8L2NsaXBQYXRoPgo8cmVjdCBzdHlsZT0ic3Ryb2tlOiBub25lOyBzdHJva2Utd2lkdGg6IDE7IHN0cm9rZS1kYXNoYXJyYXk6IG5vbmU7IHN0cm9rZS1saW5lY2FwOiBidXR0OyBzdHJva2UtZGFzaG9mZnNldDogMDsgc3Ryb2tlLWxpbmVqb2luOiBtaXRlcjsgc3Ryb2tlLW1pdGVybGltaXQ6IDQ7IGZpbGw6IHJnYigyNTUsMjU1LDI1NSk7IGZpbGwtcnVsZTogbm9uemVybzsgb3BhY2l0eTogMTsiICB4PSItMTE1IiB5PSItMTE1IiByeD0iMCIgcnk9IjAiIHdpZHRoPSIyMzAiIGhlaWdodD0iMjMwIiAvPgo8L2c+CjxnIHRyYW5zZm9ybT0ibWF0cml4KDAuOTk3OSAwIDAgMC45OTc5IDM2Ni43MjgzIDExNS4yNTc1KSIgY2xpcC1wYXRoPSJ1cmwoI0NMSVBQQVRIXzEpIiAgPgo8Y2xpcFBhdGggaWQ9IkNMSVBQQVRIXzEiID4KCTxyZWN0IHRyYW5zZm9ybT0ibWF0cml4KDEgMCAwIDEgLTEyNiAxMjYpIiB4PSItMjQxIiB5PSItMjQxIiByeD0iMzAiIHJ5PSIzMCIgd2lkdGg9IjQ4MiIgaGVpZ2h0PSI0ODIiIC8+CjwvY2xpcFBhdGg+CjxyZWN0IHN0eWxlPSJzdHJva2U6IG5vbmU7IHN0cm9rZS13aWR0aDogMTsgc3Ryb2tlLWRhc2hhcnJheTogbm9uZTsgc3Ryb2tlLWxpbmVjYXA6IGJ1dHQ7IHN0cm9rZS1kYXNob2Zmc2V0OiAwOyBzdHJva2UtbGluZWpvaW46IG1pdGVyOyBzdHJva2UtbWl0ZXJsaW1pdDogNDsgZmlsbDogcmdiKDI1NSwyNTUsMjU1KTsgZmlsbC1ydWxlOiBub256ZXJvOyBvcGFjaXR5OiAxOyIgIHg9Ii0xMTUiIHk9Ii0xMTUiIHJ4PSIwIiByeT0iMCIgd2lkdGg9IjIzMCIgaGVpZ2h0PSIyMzAiIC8+CjwvZz4KPGcgdHJhbnNmb3JtPSJtYXRyaXgoMC45OTc5IDAgMCAwLjk5NzkgMTE1LjI1NzUgMzY2LjcyODMpIiBjbGlwLXBhdGg9InVybCgjQ0xJUFBBVEhfMikiICA+CjxjbGlwUGF0aCBpZD0iQ0xJUFBBVEhfMiIgPgoJPHJlY3QgdHJhbnNmb3JtPSJtYXRyaXgoMSAwIDAgMSAxMjYgLTEyNikiIHg9Ii0yNDEiIHk9Ii0yNDEiIHJ4PSIzMCIgcnk9IjMwIiB3aWR0aD0iNDgyIiBoZWlnaHQ9IjQ4MiIgLz4KPC9jbGlwUGF0aD4KPHJlY3Qgc3R5bGU9InN0cm9rZTogbm9uZTsgc3Ryb2tlLXdpZHRoOiAxOyBzdHJva2UtZGFzaGFycmF5OiBub25lOyBzdHJva2UtbGluZWNhcDogYnV0dDsgc3Ryb2tlLWRhc2hvZmZzZXQ6IDA7IHN0cm9rZS1saW5lam9pbjogbWl0ZXI7IHN0cm9rZS1taXRlcmxpbWl0OiA0OyBmaWxsOiByZ2IoMjU1LDI1NSwyNTUpOyBmaWxsLXJ1bGU6IG5vbnplcm87IG9wYWNpdHk6IDE7IiAgeD0iLTExNSIgeT0iLTExNSIgcng9IjAiIHJ5PSIwIiB3aWR0aD0iMjMwIiBoZWlnaHQ9IjIzMCIgLz4KPC9nPgo8ZyB0cmFuc2Zvcm09Im1hdHJpeCgwLjk5NzkgMCAwIDAuOTk3OSAzNjYuNzI4MyAzNjYuNzI4MykiIGNsaXAtcGF0aD0idXJsKCNDTElQUEFUSF8zKSIgID4KPGNsaXBQYXRoIGlkPSJDTElQUEFUSF8zIiA+Cgk8cmVjdCB0cmFuc2Zvcm09Im1hdHJpeCgxIDAgMCAxIC0xMjYgLTEyNikiIHg9Ii0yNDEiIHk9Ii0yNDEiIHJ4PSIzMCIgcnk9IjMwIiB3aWR0aD0iNDgyIiBoZWlnaHQ9IjQ4MiIgLz4KPC9jbGlwUGF0aD4KPHJlY3Qgc3R5bGU9InN0cm9rZTogbm9uZTsgc3Ryb2tlLXdpZHRoOiAxOyBzdHJva2UtZGFzaGFycmF5OiBub25lOyBzdHJva2UtbGluZWNhcDogYnV0dDsgc3Ryb2tlLWRhc2hvZmZzZXQ6IDA7IHN0cm9rZS1saW5lam9pbjogbWl0ZXI7IHN0cm9rZS1taXRlcmxpbWl0OiA0OyBmaWxsOiByZ2IoMjU1LDI1NSwyNTUpOyBmaWxsLXJ1bGU6IG5vbnplcm87IG9wYWNpdHk6IDE7IiAgeD0iLTExNSIgeT0iLTExNSIgcng9IjAiIHJ5PSIwIiB3aWR0aD0iMjMwIiBoZWlnaHQ9IjIzMCIgLz4KPC9nPgo8L3N2Zz4=&logo-size=auto)](https://github.com/lanmessenger/lanmessenger/releases/latest) [![Linux](https://img.shields.io/badge/Linux-%23FCC624.svg?style=for-the-badge&logo=linux&logoColor=black)](https://github.com/lanmessenger/lanmessenger/releases/latest) [![Flathub](https://img.shields.io/badge/Flathub-black?style=for-the-badge&logo=flathub&logoColor=white&logoSize=auto)](https://flathub.org/apps/io.github.lanmessenger.lmc)



**A free, open-source instant messaging application for local networks.**

LAN Messenger lets you exchange messages and files with other users on your
local network. No dedicated messaging server or internet connection required.

<!--Choose One Banner-->
<!--Grey and Blue--><img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/310be835-f9bb-400d-902d-ebe28ff7ae48" />
<!--Blue <img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/d06ae37c-f6a2-4d0a-89cc-0532b6d64aee" /> -->

</div>
<br>


## Features

- **Instant Messaging**: chat with other users on your local network.
- **Encrypted Messaging**: protect message privacy with AES-256 encryption and RSA-2048.
- **Broadcast Messages**: send messages to everyone on the network or select specific recipients.
- **File Transfer**: send files directly to other users on your local network.
- **Contact Groups**: organize your contacts into groups for easier navigation.
- **Message History**: access your previous conversations.
- **Serverless Operation**: communicate over your local network without setting up a dedicated messaging server.
- **Offline Network Operation**: keep communicating over your local network when internet access is unavailable.
- **Multiple Languages**: use the interface in any of the 21 supported languages.
- **Cross-platform Support**: available for Windows, macOS, and Linux.

## Screenshots

| Windows | macOS | Linux |
|---------|-------|-------|
| [![Windows](https://lanmessenger.github.io/images/screenshots/win11-desktop-min.jpg)](https://lanmessenger.github.io/images/screenshots/win11-desktop.png) | [![macOS](https://lanmessenger.github.io/images/screenshots/mac-desktop-min.jpg)](https://lanmessenger.github.io/images/screenshots/mac-desktop.png) | [![Linux](https://lanmessenger.github.io/images/screenshots/linux-desktop-min.jpg)](https://lanmessenger.github.io/images/screenshots/linux-desktop.png) |

## Quick Start

1. Download the package for your operating system (`.exe` for Windows, `.dmg` for macOS, or `.deb`/`.rpm`/`.pkg.tar.zst` for Linux) from the [releases page](https://github.com/lanmessenger/lanmessenger/releases).
2. Install and run LAN Messenger on two or more machines connected to the same local network. Other users should appear automatically.
3. If other users don't appear, check that the machines can communicate over the network and that the local firewall allows LAN Messenger traffic. VPN configurations or network separation may prevent peer discovery.

On macOS the DMG is ad-hoc signed and not notarized. If Gatekeeper blocks the first launch, clear the quarantine attribute once:

```bash
sudo xattr -dr com.apple.quarantine "/Applications/LAN Messenger.app"
```

See [Installing on Windows](docs/install-windows.md), [Installing on macOS](docs/install-macos.md), and [Installing on Linux](docs/install-linux.md) for details.

## Downloads and Documentation

- **Downloads:** [Browse the latest releases](https://github.com/lanmessenger/lanmessenger/releases).
- **Documentation:** [Visit the LAN Messenger website](https://lanmessenger.github.io).

## Building from Source

See [docs/build.md](docs/build.md) for prerequisites and platform-specific build instructions.

## Support and Bug Reports

Found a bug? Visit [GitHub Issues](https://github.com/lanmessenger/lanmessenger/issues).
Have a question? Join [GitHub Discussions](https://github.com/lanmessenger/lanmessenger/discussions).

When reporting a bug, include your operating system, LAN Messenger version, and steps to reproduce the issue.

## Contributing

Pull requests are welcome. LAN Messenger is written in C++ and uses Qt. See [docs/build.md](docs/build.md) for build instructions.

## License

LAN Messenger is distributed under the [GNU General Public License v3.0](LICENSE).
