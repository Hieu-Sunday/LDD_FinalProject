# sbpipe — Bài tập lớn Lập trình điều khiển thiết bị

## Môi trường kiểm thử

- Biên dịch trên Ubuntu WSL bằng GCC và GNU Make.
- Guest QEMU x86-64, kernel `5.15.163-edu`, 2 vCPU.
- Cây kernel đã cấu hình và biên dịch đặt tại `~/linux-5.15.163`. Phiên bản kernel dùng để build module phải khớp với kernel của guest.
- Dùng lại guest QEMU đã thiết lập ở Lab 1. Cấu hình QEMU có `-smp 2` và chuyển tiếp SSH từ cổng `2222` trên Windows vào cổng `22` của guest.

## Cấu trúc mã nguồn

| Thư mục | Nội dung |
| --- | --- |
| `ring_buffer/` | FIFO qua điểm vòng, hai thiết bị độc lập và lỗi `ESPIPE` |
| `blocking_io/` | Đọc, ghi chặn, EOF và `O_NONBLOCK` |
| `poll_signal/` | `poll()` và tín hiệu ngắt thao tác đang chờ |
| `error_handling/` | `EFAULT` và kiểm thử gỡ module |
| `stress_test/` | Driver dùng cho bộ test và test 4 writer, 4 reader chạy ít nhất 60 giây |
| `lock_fault/` | Bản thử giữ mutex khi chờ đọc để kiểm tra khả năng phát hiện lỗi của bộ test |
| `final_suite/` | Kiểm tra ghi một phần và script chạy toàn bộ |

## Biên dịch và đóng gói

Trong Ubuntu WSL, mở thư mục repository trên hệ thống tệp Linux, hoặc chép mã nguồn từ checkout Windows sang thư mục build trong WSL:

```bash
repo='/mnt/c/Users/truon/Documents/LapTrinhC_C++/LDD_FinalProject'
build_dir="$HOME/LDD/build/LDD_FinalProject"

mkdir -p "$build_dir"
cp "$repo/Makefile" "$build_dir/"
for dir in ring_buffer blocking_io poll_signal error_handling stress_test lock_fault final_suite; do
    cp -r "$repo/$dir" "$build_dir/"
done

cd "$build_dir"
make bundle KDIR="$HOME/linux-5.15.163"
```

`make bundle` tạo `sbpipe-qemu.tar.gz` gồm module, chương trình test đã biên dịch và các script cần để chạy trên guest. Tham số `KDIR` trỏ tới cây kernel của guest. Nếu repository đã được clone trực tiếp vào WSL, chạy lệnh `make bundle` từ thư mục clone.

## Chuyển sang QEMU

Từ thư mục build trong WSL:

```bash
mkdir -p /mnt/c/workspace/ldd_build
cp sbpipe-qemu.tar.gz /mnt/c/workspace/ldd_build/
```

Trong Windows PowerShell, thay `GUEST_USER` bằng tài khoản trong QEMU:

```powershell
scp -P 2222 C:\workspace\ldd_build\sbpipe-qemu.tar.gz GUEST_USER@127.0.0.1:./
```

## Chạy toàn bộ bộ test

Trong QEMU:

```bash
mkdir -p ~/modules/LDD_Git
tar -xzf ~/sbpipe-qemu.tar.gz -C ~/modules/LDD_Git
cd ~/modules/LDD_Git/final_suite

uname -m
uname -r
nproc

if lsmod | grep -q '^sbpipe '; then
    sudo rmmod sbpipe
fi

set -o pipefail
sudo bash ./run_all.sh 2>&1 | tee final_suite.log
```

Script nạp driver từ `stress_test/sbpipe.ko` cho các ca chức năng. Các ca cần kiểm tra điểm vòng hoặc trạng thái đầy dùng `capacity=64`. Stress test dùng `capacity=4096`, với 4 writer và 4 reader. Mỗi writer ghi bản ghi 64 byte trong ít nhất 60 giây. Reader đối chiếu mã writer, số thứ tự và nội dung để phát hiện mất, lặp hoặc trộn dữ liệu.

Cuối lượt chạy, script dùng module thử ở `lock_fault/` để xác nhận bộ test phát hiện lỗi giữ mutex khi chờ đọc. Dòng báo `Connection timed out` trong riêng ca này là kết quả mong đợi. Script đạt khi kết thúc với `PASS  ALL TESTS` và mã thoát `0`.

Giữ nguyên `final_suite.log` và `dmesg_full.log` để làm phụ lục báo cáo. `dmesg_suite.log` là phần log tính từ lúc bắt đầu kiểm thử.
