{ config, lib, ... }:

let
  cfg = config.hardware.asusE510MabKeyboardBacklight;
  driver = config.boot.kernelPackages.callPackage ./package.nix { };
in
{
  options.hardware.asusE510MabKeyboardBacklight.enable =
    lib.mkEnableOption "the ASUS E510MAB keyboard-backlight workaround";

  config = lib.mkIf cfg.enable {
    boot.extraModulePackages = [ driver ];
    boot.kernelModules = [ "asus_kbd_backlight" ];
  };
}
