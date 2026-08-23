{
  lib,
  stdenv,
  kernel,
  kernelModuleMakeFlags,
}:

stdenv.mkDerivation {
  pname = "asus-kbd-backlight";
  version = "0.1";

  src = lib.cleanSource ./.;

  hardeningDisable = [ "pic" ];
  nativeBuildInputs = kernel.moduleBuildDependencies;

  makeFlags = kernelModuleMakeFlags ++ [
    "KDIR=${kernel.dev}/lib/modules/${kernel.modDirVersion}/build"
  ];

  installPhase = ''
    runHook preInstall
    install -Dm444 asus_kbd_backlight.ko \
      "$out/lib/modules/${kernel.modDirVersion}/extra/asus_kbd_backlight.ko"
    runHook postInstall
  '';

  meta = {
    description = "ASUS E510MAB keyboard-backlight ACPI workaround";
    homepage = "https://github.com/jefflikesbagels/asus-e510mab-kbd-backlight";
    license = lib.licenses.gpl2Only;
    platforms = [ "x86_64-linux" ];
  };
}
