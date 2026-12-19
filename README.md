# sbpipe — Bài tập lớn Lập trình điều khiển thiết bị

Module `sbpipe` tạo hai thiết bị ký tự độc lập `/dev/sbpipe0` và `/dev/sbpipe1`. Mỗi thiết bị có ring buffer riêng, hỗ trợ đọc ghi chặn, `O_NONBLOCK`, `poll()` và tín hiệu ngắt thao tác đang chờ.

## 1. Chuẩn bị môi trường

- Dùng máy ảo Linux x86-64 có ít nhất 2 vCPU, quyền `sudo` và kernel hỗ trợ nạp module. Cấu hình đã chạy toàn bộ bộ test là QEMU x86-64, 2 vCPU, Linux `5.15.163-edu`.
- Mã driver dùng API của dòng kernel 5.15. Nếu chuẩn bị VM mới, có thể dùng Ubuntu 22.04 x86-64 với kernel GA 5.15 và headers khớp phiên bản đang chạy. Kết quả kiểm thử kèm bài được ghi trên cấu hình QEMU nêu trên.
- Cần Git, GCC, GNU Make và các công cụ Linux thông thường như Bash, `kmod`, `tar` và `timeout`. Trên Ubuntu có thể cài công cụ cơ bản bằng `sudo apt install git build-essential kmod`.
- `KDIR` là đường dẫn đến thư mục build hoặc bộ headers của **kernel sẽ nạp module**. Với kernel Ubuntu do bản phân phối cung cấp, cài `sudo apt install "linux-headers-$(uname -r)"` **trong guest** nếu còn thiếu. Với kernel tùy chỉnh như `5.15.163-edu`, dùng cây build đã chuẩn bị của đúng kernel guest.

Tài liệu tham khảo về [build module ngoài cây kernel](https://docs.kernel.org/kbuild/modules.html) và [các dòng kernel Ubuntu](https://ubuntu.com/kernel/lifecycle).

## 2. Lấy mã nguồn

Mở terminal trên hệ thống tệp Linux, ví dụ trong thư mục home của máy ảo hoặc Ubuntu WSL:

```bash
cd "$HOME"
git clone https://github.com/Hieu-Sunday/LDD_FinalProject.git
cd LDD_FinalProject
```

Có thể dùng **Code → Download ZIP** trên trang GitHub rồi giải nén và mở terminal tại thư mục chứa `Makefile`. Tài khoản tải hoặc clone cần có quyền đọc repository.

## 3. Build

### Build trực tiếp trong máy ảo Linux

Kiểm tra cấu hình guest và chạy từ thư mục gốc vừa clone:

```bash
uname -m
uname -r
nproc

KDIR="/lib/modules/$(uname -r)/build"
test -f "$KDIR/Makefile" &&
    test "$(make -s -C "$KDIR" kernelrelease)" = "$(uname -r)" &&
    make KDIR="$KDIR"
```

Nếu đường dẫn mặc định thiếu trên guest dùng kernel tùy chỉnh, đặt lại `KDIR` thành đường dẫn cây build tương ứng rồi chạy lại các dòng kiểm tra và `make`. Sau khi build thành công, chuyển tới mục **Chạy toàn bộ bộ test**.

### Build trên Ubuntu WSL và chuyển sang QEMU

Trên **QEMU**, ghi lại kết quả `uname -r`. Trên **Ubuntu WSL**, đứng ở thư mục gốc repository và thay giá trị `KDIR` bằng đường dẫn cây build kernel QEMU trên máy mình. Thay `GUEST_RELEASE` bằng kết quả vừa ghi.

```bash
KDIR="$HOME/path/to/kernel-build"
GUEST_RELEASE="5.15.163-edu"

test -f "$KDIR/Makefile" &&
    test "$(make -s -C "$KDIR" kernelrelease)" = "$GUEST_RELEASE" &&
    make bundle KDIR="$KDIR"
```

`make bundle` tạo `sbpipe-qemu.tar.gz` gồm hai bản module, các chương trình test và script. Khi build từ WSL, chọn `KDIR` theo kernel **QEMU**.

In đường dẫn Windows của tệp vừa build trong **WSL**:

```bash
wslpath -w "$PWD/sbpipe-qemu.tar.gz"
```

Trong **PowerShell**, thay `DUONG_DAN_WINDOWS_IN_O_TREN` bằng đường dẫn vừa in và `GUEST_USER` bằng tài khoản trong QEMU. Ví dụ dưới dùng cổng SSH 2222 chuyển tiếp từ máy host sang guest.

```powershell
$archive = 'DUONG_DAN_WINDOWS_IN_O_TREN'
$localArchive = Join-Path $env:TEMP 'sbpipe-qemu.tar.gz'
Copy-Item -LiteralPath $archive -Destination $localArchive
scp -P 2222 $localArchive 'GUEST_USER@127.0.0.1:./'
```

Trong **QEMU**, giải nén rồi đứng ở thư mục gốc của gói:

```bash
mkdir -p ~/modules/LDD_FinalProject
tar -xzf ~/sbpipe-qemu.tar.gz -C ~/modules/LDD_FinalProject
cd ~/modules/LDD_FinalProject
```

## 4. Chạy toàn bộ bộ test

Trong máy ảo, chạy từ thư mục gốc repository nếu đã build trực tiếp, hoặc từ thư mục vừa giải nén nếu build trên WSL:

```bash
cd final_suite

if lsmod | grep -q '^sbpipe '; then
    sudo rmmod sbpipe
fi

set -o pipefail
sudo bash ./run_all.sh 2>&1 | tee final_suite.log
```

Lượt chạy đạt khi có dòng `PASS  ALL TESTS` và mã thoát `0`. Bộ kiểm thử chạy stress test với 4 writer và 4 reader trong ít nhất 60 giây. Ở riêng ca `lock_fault`, dòng `Connection timed out` là dấu hiệu bộ test đã phát hiện lỗi giữ mutex khi chờ. Script kiểm tra mã thoát của ca này trước khi kết luận đạt.

Giữ `final_suite.log` và `dmesg_full.log` để đối chiếu kết quả. `dmesg_suite.log` chứa các dòng phát sinh từ mốc bắt đầu lượt test.

## Cấu trúc mã nguồn

| Thư mục | Nội dung |
| --- | --- |
| `ring_buffer/` | FIFO qua điểm vòng, hai thiết bị độc lập và lỗi `ESPIPE` |
| `blocking_io/` | Đọc ghi chặn, EOF và `O_NONBLOCK` |
| `poll_signal/` | `poll()` và tín hiệu ngắt thao tác đang chờ |
| `error_handling/` | `EFAULT` và kiểm thử gỡ module |
| `stress_test/` | Driver dùng cho bộ test và stress test đồng thời |
| `lock_fault/` | Bản module dùng để kiểm tra khả năng phát hiện lỗi đồng bộ |
| `final_suite/` | Ca ghi một phần và script chạy toàn bộ |
