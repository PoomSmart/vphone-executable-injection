# vphone-executable-injection

Enables ElleKit tweak injection into system executables (daemons such as `mobiletimerd`) on [vphone-cli](https://github.com/Lakr233/vphone-cli) VMs without modifying `vphone-cli` or `VPhone.bundle`.

## How it works

On `vphone-cli` VMs, `launchdhook-vphone.dylib` and `SystemHook-vphone.dylib` already propagate `DYLD_INSERT_LIBRARIES=/usr/lib/SystemHook-vphone.dylib` and `VPHONE_JB_ROOT` into system daemons, but `SystemHook-vphone.dylib` intentionally returns early before loading `TweakLoader.dylib` unless the binary is an app or under the bootstrap root.

This package installs a lightweight C wrapper at `/usr/lib/SystemHook-vphone.dylib` that:
1. Re-exports `/usr/lib/SystemHook-vphone-orig.dylib` (`LC_REEXPORT_DYLIB`), preserving all upstream `vphone-cli` hooks, interposes, and fixes.
2. In its constructor, skips `launchd`, `xpcproxy`, `DISABLE_TWEAKS=1` / Safe Mode, critical system daemons (`vphoned`, `logd`, `notifyd`, `usermanagerd`, `DumpPanic`), and binaries already handled by the original hook (`.app/` and bootstrap executables).
3. Loads `<VPHONE_JB_ROOT>/usr/lib/TweakLoader.dylib` via `dlopen`, allowing ElleKit to evaluate tweak `.plist` `Executables` filters.
4. Includes a `RunAtLoad` LaunchDaemon (`com.ps.vphone-executable-injection`) to automatically re-wrap `/usr/lib/SystemHook-vphone.dylib` if a `vphone-cli` update overwrites it.

## Surviving `vphone-cli` Updates

When `vphone-cli` updates the guest environment (`cfw install` or `vphoned` environment sync), it overwrites `/usr/lib/SystemHook-vphone.dylib` with the new upstream binary.

- **Automatic (on boot):** The `com.ps.vphone-executable-injection` LaunchDaemon runs `vphone-executable-injection-sync` at startup. If `/usr/lib/SystemHook-vphone.dylib` no longer matches the wrapper, it backs up the new upstream binary to `/usr/lib/SystemHook-vphone-orig.dylib` and re-installs the wrapper.
- **Manual (without rebooting):** Run `vphone-executable-injection-sync` as root over SSH after an environment update, then restart any target daemon.
- **Uninstall:** Removing the package (`dpkg -r com.ps.vphone-executable-injection`) restores `/usr/lib/SystemHook-vphone-orig.dylib` back to `/usr/lib/SystemHook-vphone.dylib`.

## Build

RootHide (`iphoneos-arm64e`, no RootHide Theos needed):

```sh
make roothide
```

Rootless (`iphoneos-arm64`, via Theos):

```sh
export THEOS_PACKAGE_SCHEME=rootless
make package FINALPACKAGE=1
```

## Verify on guest

After installing the `.deb` on the VM, restart a target daemon (e.g. `killall mobiletimerd`) and check `/var/mobile/Library/Caches/vphone-systemhook-ext.log`.
