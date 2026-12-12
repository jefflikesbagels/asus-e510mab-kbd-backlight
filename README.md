# ASUS E510MAB keyboard-backlight workaround

Out-of-tree Linux driver for an ASUS E510MAB motherboard installed in a
backlit L510MA chassis.

On the tested machine, BIOS `E510MAB.313` contains working `GLKB` and `SLKB`
ACPI methods, but `GLKB(1)` incorrectly reports that the keyboard backlight is
absent. As a result, `asus_wmi` does not register `asus::kbd_backlight`, and
firmware suppresses the keyboard-backlight Fn-key events.

This driver:

- is restricted by DMI to `ASUSTeK COMPUTER INC.` / `E510MAB`;
- registers `/sys/class/leds/asus::kbd_backlight` with levels 0 through 3;
- sets the backlight to maximum brightness when the driver loads;
- changes brightness only through `\_SB.PCI0.SBRG.EC0.SLKB` values
  `0x80` through `0x83`;
- handles EC queries `0x0C` and `0x0D` so the Fn key cycles
  off, low, medium, high, then off;
- does not expose raw EC access, modify firmware or SPI storage, or install a
  DSDT override.

Hardware testing was performed on Debian 13 with kernel `6.12.101+deb13-amd64`
and BIOS `E510MAB.313`. The NixOS 26.11 build and module lookup were verified
on x86_64 with Linux `6.18.67`. Use it only if you have independently confirmed that
calling `SLKB(0x80)` through `SLKB(0x83)` controls your keyboard correctly.

## Debian installation (DKMS)

Install DKMS, a compiler, Make, and the headers for the running kernel first.
On Debian:

```bash
sudo apt install dkms build-essential linux-headers-$(uname -r)
```

Copy this repository into the DKMS source directory and build it:

```bash
sudo install -d -o root -g root -m 0755 /usr/src/asus-kbd-backlight-0.1
sudo install -o root -g root -m 0644 \
  asus_kbd_backlight.c Makefile dkms.conf \
  /usr/src/asus-kbd-backlight-0.1/

sudo dkms add -m asus-kbd-backlight -v 0.1
sudo dkms build -m asus-kbd-backlight -v 0.1
sudo dkms install -m asus-kbd-backlight -v 0.1

sudo install -o root -g root -m 0644 \
  asus-kbd-backlight.conf \
  /etc/modules-load.d/asus-kbd-backlight.conf

sudo modprobe asus_kbd_backlight
```

If Secure Boot is enabled and the module is rejected, enroll the DKMS signing
certificate according to your distribution's Secure Boot documentation. On
Debian, the locally generated certificate is commonly
`/var/lib/dkms/mok.pub`.

## NixOS 26.11 installation

DKMS is not used on NixOS. Clone the repository somewhere alongside your
NixOS configuration; for example:

```bash
sudo git clone \
  https://github.com/jefflikesbagels/asus-e510mab-kbd-backlight.git \
  /etc/nixos/asus-e510mab-kbd-backlight
```

Import the included NixOS module and enable it in `configuration.nix`:

```nix
{
  imports = [
    ./hardware-configuration.nix
    ./asus-e510mab-kbd-backlight/nixos-module.nix
  ];

  hardware.asusE510MabKeyboardBacklight.enable = true;
}
```

Then build the new system generation and reboot:

```bash
sudo nixos-rebuild switch
sudo reboot
```

The package is built against `config.boot.kernelPackages.kernel`, added to
`boot.extraModulePackages`, and loaded through `boot.kernelModules`. It will
therefore be rebuilt with the selected NixOS kernel.

If NixOS is configured to enforce signed kernel modules under Secure Boot,
the resulting module must be signed by a key trusted by that NixOS boot
configuration. The Debian DKMS/MOK setup is not reused by the Nix derivation.

### Check the NixOS build without installing

From the repository root on x86_64 Linux with Nix installed, run:

```bash
nix-build -I nixpkgs=channel:nixos-26.11 ./check.nix --no-out-link
```

This evaluates the enabled NixOS module, checks the boot module list, and
uses `modinfo` to verify that the driver in the assembled module tree matches
the channel's default kernel. It also checks that `modules_install` produced
a nonempty `asus_kbd_backlight.ko.cer` and that NixOS included that certificate
in `modules.cer`. The check does not load the driver or test the hardware.

## Verify

```bash
cat /sys/class/leds/asus::kbd_backlight/max_brightness
echo 1 | sudo tee /sys/class/leds/asus::kbd_backlight/brightness
echo 0 | sudo tee /sys/class/leds/asus::kbd_backlight/brightness
```

`max_brightness` should report `3`. The backlight Fn key should cycle through
all four states.

## Remove from Debian

```bash
sudo modprobe -r asus_kbd_backlight
sudo rm /etc/modules-load.d/asus-kbd-backlight.conf
sudo dkms remove -m asus-kbd-backlight -v 0.1 --all
sudo rm -r /usr/src/asus-kbd-backlight-0.1
```

On NixOS, set `hardware.asusE510MabKeyboardBacklight.enable = false;` or remove
the module import and option, then run `sudo nixos-rebuild switch` and reboot.

## License

GPL-2.0-only. See `LICENSE`.
