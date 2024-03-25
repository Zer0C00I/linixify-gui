# linixify-gui

Linixify-gui is a rewriten version of [Tunic](https://github.com/mikeslattery/tunic/) project in c++

Install Linux over or alongside an existing Windows install, straight from Windows,
without requiring to boot from external media like a flash drive or making UEFI/BIOS configuration changes.

![Alt text](https://codeberg.org/viperultra/linixify-gui/raw/branch/master/media/screen1.jpg) <!-- primary form -->
![Alt text](https://codeberg.org/viperultra/linixify-gui/raw/branch/master/media/screen2.jpg) <!-- installation form -->

### What Linixify Does

* Validates your system meets Linixify requirements.
* Asks all questions at beginning  (so you don't have to babysit the install).
* Disables Windows fast boot.
* Provides Linux Mint, Ubuntu and most official Ubuntu flavors.
* Downloads the Linux .iso file for you.
* Installs Grub with Secure Boot support.
* Calculates Linux equivalent values for your Windows locale and user account.
* Reboots and runs the Ubiquity installer, automated, (fully in RAM with mounts to the iso removed).
* Reboots into your final installed Linux!

### Requirements

* Windows Vista and newer
* x64 bit cpu
* At least 15 GB of free disk space
* UEFI/BIOS
* Administrator user permissions
* Internet access
* AC Wall Power

### Limitations

* Currently, Linixify only installs official flavors of Ubuntu and Linux Mint.
* Due to the nature of what Linixify does, it may show up as a false positive on some malware scans.
* Currently, no dual boot,only supported using whole disk.
* In Virtualbox installer of mint fails with pressed periodically.In qemu work properly 
## Getting Started

### Preparation

* Backup your data!

Before you start, make sure to backup up an image of your entire disk(s).
Linixify does not assist with full disk backup.

No, really.  Backup your data.!!!

* Close all other running applications.

### Usage

1. Download and run the from releases.
2. Answer questions.
3. Let it run.  It may take a long time.
4. Enjoy your new Linux OS!

## Legal Stuff

### License

Distributed under the [GNU General Public License, version 3](https://www.gnu.org/licenses/gpl-3.0.html).

### Disclaimer

This software could inadvertantly and permanently destroy all data, leave a computer unbootable,
or otherwise leave a computer in an undesirable state.
This software comes as-is with absolutely no warranty.
Read sections [15, 16, and 17](https://www.gnu.org/licenses/gpl-3.0.html#section15)
of the GNU GPL version 3 license for more information.

