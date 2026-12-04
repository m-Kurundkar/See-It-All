# See-It-All

[![CI](https://github.com/m-Kurundkar/See-It-All/actions/workflows/ci.yml/badge.svg)](https://github.com/m-Kurundkar/See-It-All/actions/workflows/ci.yml)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](#license)
![Windows 10/11](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6.svg?logo=windows&logoColor=white)

**Think Task Manager + WizTree + Resource Monitor.**

Find out what a game or app is up to on your device. \
Spot runaway processes, heavy child trees, disk hogs, and duplicate files from one Windows desktop dashboard.

<p align="center">
  <img src="assets/Game.jpg" alt="See-It-All Game Analysis" width="850" />
</p>

## Why Use It
 **Lightweight:** Made to analyse your resources, not to use them up.\
 **See the whole app.** \
 **Hunt down disk bloat.** \
 **Compare two apps side by side.**

## Screenshots

| Dashboard | Disk Analysis |
| :---: | :---: |
| ![Dashboard View](assets/SC1.png) | ![Disk Analysis View](assets/SC2.png) |

| Process Tree | Compare |
| :---: | :---: |
| ![Process Tree View](assets/SC3.png) | ![Compare View](assets/SC4.png) |

## How It Works

```mermaid
flowchart LR
  subgraph Sources["Where Data Comes From (Windows)"]
    direction TB
    S1["Toolhelp32, PSAPI, ProcessTimes & IoCounters"]
    S2["Registry Uninstall, Steam VDF/ACF, Epic .item & GOG"]
    S3["std::filesystem, Magic Bytes & CNG BCrypt"]
  end

  subgraph Engine["Core Engine & SQLite3"]
    direction TB
    PM["ProcessMonitor & ProcessTree\n(RAM, CPU %, Threads, Handles, Disk I/O)"]
    AR["AppResolver\n(App Name & Install Directory)"]
    DA["DiskAnalyzer\n(Sizes, MIME Types, SHA-256 Duplicates)"]
    RC["ResourceCollector & SQLite3 (WAL)\n(History & Correlation Events)"]

    PM --> RC
    AR --> RC
  end

  subgraph UI["Qt 6 Dashboard"]
    direction TB
    U1["Dashboard & Live Charts"]
    U2["Disk Analysis & Treemap"]
    U3["Process Tree & Compare"]
  end

  S1 --> PM
  S2 --> AR
  S3 --> DA
  RC --> U1
  DA --> U2
  PM --> U3
  RC --> U3
```
```