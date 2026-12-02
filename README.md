x86_64 kernel based on the Limine C template.

qemu-system-x86_64 -M q35 -cdrom tung-tung-larp-os-x86_64.iso -boot d -m 2G -accel tcg -cpu max -vga none -device virtio-vga,disable-modern=on

& 'C:\Program Files\qemu\qemu-system-x86_64.exe' -M q35 -cdrom 'D:\! ttlOS\tung-tung-larp-os-x86_64.iso' -boot d -m 2G -accel tcg -cpu max -vga none -device virtio-vga,disable-modern=on

## Optional Doom IWAD

To enable Doom, build with a legally obtained Doom IWAD by setting `DOOM_WAD` to its local path. The file is copied into the generated ISO as `boot/doom1.wad`; it is not added to the repository.

From an MSYS2 shell, use an MSYS-style path for Windows drives (for example, `C:\Games\DOOM1.WAD` becomes `/c/Games/DOOM1.WAD`):

```sh
make DOOM_WAD=/c/path/to/DOOM1.WAD
```

Replace the example path with the location of your own IWAD. Without `DOOM_WAD`, the OS still builds, but Doom is unavailable.