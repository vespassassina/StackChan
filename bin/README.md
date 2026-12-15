# Prebuilt firmware

`stackchan-v0.4.0-full.bin` is the whole flash image for the M5Stack CoreS3 (ESP32-S3, 16 MB).

```bash
esptool.py --chip esp32s3 -b 460800 write-flash 0x0 stackchan-v0.4.0-full.bin
```

Check it with `shasum -a 256 -c SHA256SUMS.txt`. Also on the v0.4.0 release page.
