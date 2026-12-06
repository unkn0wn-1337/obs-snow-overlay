<div align="center">

# OBS Snow Overlay

### A modern, GPU-accelerated snow particle source for OBS Studio

[![Release](https://img.shields.io/github/v/release/unkn0wn-1337/obs-snow-overlay?style=for-the-badge&color=5ab0ff&label=Release)](https://github.com/unkn0wn-1337/obs-snow-overlay/releases)
[![OBS](https://img.shields.io/badge/OBS_Studio-31%2B-302E31?style=for-the-badge&logo=obsstudio&logoColor=white)](https://obsproject.com/)
[![Platform](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D6?style=for-the-badge&logo=windows&logoColor=white)](#-requirements)
[![License](https://img.shields.io/badge/License-GPLv2-4ade80?style=for-the-badge)](LICENSE)

**[📥 Download](https://github.com/unkn0wn-1337/obs-snow-overlay/releases)** · **[✨ Features](#-features)** · **[📦 Installation](#-installation)** · **[🎮 Usage](#-usage)** · **[🛠️ Build](#️-building-from-source)**

</div>

<br>

---

<br>

## 📖 About

**OBS Snow Overlay** adds smooth, beautiful snowfall to your scenes. Every flake is rendered directly on the **GPU** in a single draw call, so even **thousands of flakes** stay fluid with almost no performance impact.

It was built as a **modern replacement** for outdated snow plugins: made for current OBS versions, fully customizable and packed into a **single DLL**.

<br>

---

<br>

## ✨ Features

<table>
<tr>
<td width="50%" valign="top">

### 🎨 Appearance
- Up to **5000 flakes**
- Adjustable **size**, **color**, **opacity**
- Soft or sharp flake **edges**
- **Depth effect**: far flakes are small and slow, close ones big and fast

</td>
<td width="50%" valign="top">

### 🌬️ Motion
- Adjustable **fall speed**
- **Wind** in both directions
- Random **wind gusts**
- Natural **sway**

</td>
</tr>
<tr>
<td width="50%" valign="top">

### 🧍 Layers
- **Background only** mode
- **Foreground only** mode
- Adjustable **layer split**
- Use two instances to **stand inside the snow**

</td>
<td width="50%" valign="top">

### 📷 Avoid Area
- **Follows a source** automatically (e.g. your webcam)
- Or a **custom rectangle**
- Flakes **drift around**, **vanish behind** or **land & melt**
- Adjustable **padding** and **strength**

</td>
</tr>
<tr>
<td width="50%" valign="top">

### 🌅 Smooth Start
- Snow **fades in** when the source is shown
- Optionally **starts falling from the top**
- Adjustable **fade-in duration**

</td>
<td width="50%" valign="top">

### ⌨️ Hotkeys & More
- **Start / stop** snowfall via hotkey
- Stopping lets remaining flakes **fall out naturally**
- Everything built into **one DLL**
- **English & German** interface

</td>
</tr>
</table>

<br>

---

<br>

## 📋 Requirements

| Requirement | Version |
|:--|:--|
| 🎥 **OBS Studio** | 31 or newer |
| 🪟 **Operating System** | Windows 10 / 11 (64-bit) |

<br>

---

<br>

## 📦 Installation

> [!IMPORTANT]
> Close OBS Studio before installing or updating.

### 🚀 Option 1: Installer (recommended)

1. Download `obs-snow-overlay-setup.exe` from the [Releases](https://github.com/unkn0wn-1337/obs-snow-overlay/releases) page
2. Run it and click **Install**
3. Start OBS → **Sources** → **+** → **OBS Snow Overlay**

### 🗂️ Option 2: Manual (ZIP)

1. Download `obs-snow-overlay-windows-x64.zip` from the [Releases](https://github.com/unkn0wn-1337/obs-snow-overlay/releases) page
2. Extract it to:
   ```
   C:\ProgramData\obs-studio\plugins\
   ```
3. The result should look like this:
   ```
   C:\ProgramData\obs-studio\plugins\
   └── obs-snow-overlay\
       └── bin\
           └── 64bit\
               └── obs-snow-overlay.dll
   ```
4. Start OBS → **Sources** → **+** → **OBS Snow Overlay**

<br>

---

<br>

## 🎮 Usage

1. Add **OBS Snow Overlay** as a new source
2. Set the size to your canvas resolution (default **1920 × 1080**)
3. Tweak everything in the properties window. **All changes apply live.**

### ⌨️ Hotkeys

Go to **Settings** → **Hotkeys** and search for **Snow Overlay**:

| Hotkey | Action |
|:--|:--|
| `Snow Overlay: Start snowfall` | Snow slowly starts falling again from the top |
| `Snow Overlay: Stop snowfall` | No new flakes, remaining ones fall out naturally |

### 💡 Tips

> [!TIP]
> **Stand inside the snow:** Add two instances, one set to **Background only** *below* your webcam and one set to **Foreground only** *above* it.

> [!TIP]
> **Keep your face clear:** Enable **Avoid Area**, choose your webcam source and select **Flakes drift around it**. The area follows your webcam automatically when you move it.

> [!TIP]
> **Fade out the whole source:** Right-click the source → **Hide Transition** → **Fade**.

<br>

---

<br>

## 🛠️ Building from Source

<details>
<summary><b>Click to expand</b></summary>

<br>

**Requirements**

- Visual Studio 2022 with **Desktop development with C++**
- **Windows 11 SDK (10.0.22621.0)**, works on Windows 10 too
- **CMake** 3.28 or newer
- **Git**

**Build**

```bash
git clone https://github.com/unkn0wn-1337/obs-snow-overlay.git
cd obs-snow-overlay
cmake --preset windows-x64
cmake --build --preset windows-x64 --config RelWithDebInfo
```

The first configure downloads the OBS SDK automatically and takes a few minutes.

**Output**

```
build_x64\RelWithDebInfo\obs-snow-overlay.dll
```

Based on the official [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate).

</details>

<br>

---

<br>

## 📄 License

This project is licensed under the **GNU General Public License v2.0**. See [`LICENSE`](LICENSE) for details.

<br>

---

<div align="center">

<br>

© 2026 · [unkn0wn1337.de](https://unkn0wn1337.de/)

<br>

</div>