let
  inherit (import <nixpkgs/nixos> {
    configuration = {
      imports = [ ./nixos-module.nix ];
      hardware.asusE510MabKeyboardBacklight.enable = true;
      system.stateVersion = "26.11";
    };
  }) config pkgs;
  version = config.boot.kernelPackages.kernel.modDirVersion;
in
assert builtins.elem "asus_kbd_backlight" config.boot.kernelModules;
pkgs.runCommand "check-asus-kbd-backlight-${version}" { nativeBuildInputs = [ pkgs.kmod pkgs.python3 ]; } ''
  tree=${config.system.modulesTree}
  modinfo -b "$tree" -k ${version} -F vermagic asus_kbd_backlight > "$out"
  test "$(cut -d ' ' -f1 "$out")" = "${version}"

  # The certificate keeps the .ko.cer suffix even when the module is compressed.
  module=$(modinfo -b "$tree" -k ${version} -F filename asus_kbd_backlight)
  python3 - "$module" "$tree/lib/modules/${version}/modules.cer" <<'PY'
  from pathlib import Path
  import sys

  cert = Path(sys.argv[1]).with_name("asus_kbd_backlight.ko.cer")
  data = cert.read_bytes()
  if not data or data not in Path(sys.argv[2]).read_bytes():
      sys.exit(f"{cert} is empty or missing from modules.cer")
  PY
''
