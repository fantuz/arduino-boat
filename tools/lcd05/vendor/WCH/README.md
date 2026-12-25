# WCH USB serial driver for compatible boards

`CH341SER.EXE` is the unchanged [WCH Windows installer](https://www.wch-ic.com/downloads/ch341ser_exe.html) v4.0 for CH340 and CH341 USB serial interfaces, published by Nanjing Qinheng Microelectronics Co., Ltd. WCH provides this package for distribution with products. The vendor's terms apply. Use it only for a matching USB chip.

The Pages build includes this signed copy because the [vendor download](https://www.wch-ic.com/download/file?id=65) can change and may be unavailable to the build runner. The packager checks SHA-256 and the Windows job verifies the signer. Neither runs the installer.

SHA-256 `458c37bdafbe4ce3cd0baf728c232b4b765b36d7463956e9b94cdf099212cad1`

For an update, check the package version and distribution terms with WCH, verify the Authenticode signature and update both the file and the corresponding digest in [the Windows packager](../../windows_kit.py).
