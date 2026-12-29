# Third-party firmware libraries

TinyUSB is pinned to 0.18.0 (86ad6e56c1700e85f1c5678607a762cfe3aa2f47) as a Git submodule, with upstream MIT license intact. Run `git submodule update --init third_party/tinyusb` after switching to this branch. No board BSP, HAL, host classes or upstream examples are compiled. `src/libusb/` contains explicit translation units for the existing SDK_embedded make rules; keeping the upstream tree outside src prevents recursive source discovery from compiling unused ports.
