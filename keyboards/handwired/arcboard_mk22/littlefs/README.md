# LittleFS (vendored)

An unmodified copy of `lfs.c`, `lfs.h`, `lfs_util.c`, `lfs_util.h` and `LICENSE.md` from
[littlefs-project/littlefs](https://github.com/littlefs-project/littlefs), release **v2.11.3** (commit `6cb4e86540eca0d9ba62500a298385c9d863c8be`, 2026-03-24).
BSD-3-Clause: keep `LICENSE.md` with it, and its notice in any docs shipped with boards.

Don't edit these files. Configure LittleFS from `../rules.mk` (`LFS_*` defines) and `../storage_fs.c` (`struct lfs_config`).
To update: copy the same five files from a newer release tag and change the version above.
