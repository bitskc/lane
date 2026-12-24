# Design

One table row each. Only directories confirmed from a primary source
(checked 2026-12-24):

- Helium, `net.imput.helium` on Linux and macOS:
  https://github.com/imputnet/helium/tree/main/patches/helium
  (`linux/change-chromium-branding.patch`, `macos/change-product-dir-name.patch`).
- Yandex Browser, `~/.config/yandex-browser` and
  `~/Library/Application Support/Yandex/YandexBrowser`:
  https://yandex.com/support/browser/en/personalization/transfer.html
  The beta stays a single entry.
- Chrome channels:
  https://chromium.googlesource.com/chromium/src/+/main/docs/user_data_dir.md
- Windows folders: Chrome channels from the same Chromium page; Helium
  `imput/Helium` (`helium/windows/change-branding.patch`); Yandex from its
  support page above.
- Edge Beta, Dev and Canary on all three systems:
  https://learn.microsoft.com/en-us/microsoft-edge/web-ai/devtools-mcp-server
- Opera GX, macOS only, `com.operasoftware.OperaGX`:
  https://github.com/Homebrew/homebrew-cask/blob/master/Casks/o/opera-gx.rb

Left out, not confirmed:

- Mullvad Browser: its Linux package redirects `HOME` in a launcher script and
  the tarball keeps data beside the program; the final profile path needs a
  real install.
- Comet: the Homebrew cask lists two candidate directories.
- Dia: no source for the directory.
