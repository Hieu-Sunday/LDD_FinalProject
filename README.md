# sbpipe

Bài tập lớn Lập trình điều khiển thiết bị. Module tạo hai thiết bị ký tự `/dev/sbpipe0` và `/dev/sbpipe1`, mỗi thiết bị có ring buffer riêng.

## 1. Cấu trúc mã nguồn

| Thư mục | Nội dung |
| --- | --- |
| `ring_buffer/` | FIFO, kiểm thử qua điểm vòng, hai thiết bị độc lập và `ESPIPE` |
| `blocking_io/` | Đọc ghi chặn, EOF và `O_NONBLOCK` |
| `poll_signal/` | `poll()` và tín hiệu ngắt khi chờ đọc hoặc ghi |
| `error_handling/` | Kiểm thử `EFAULT` và gỡ module |
| `stress_test/` | Driver dùng cho bài nộp và stress test với 4 writer, 4 reader |
| `lock_fault/` | Driver thử có lỗi giữ mutex khi chờ đọc |
| `final_suite/` | Test ghi một phần và script `run_all.sh` |
| `log/` | Minh chứng lần kiểm thử cuối gồm kết quả chạy test (`final_suite.log`), log kernel đầy đủ (`dmesg_full.log`) và log kernel trong thời gian chạy test (`dmesg_suite.log`). |

`Makefile` ở thư mục gốc dùng để biên dịch driver và các chương trình test.

## 2. Clone và biên dịch

Bài được kiểm thử trên QEMU x86-64, kernel `5.15.163-edu`, 2 vCPU. Cần Git, GCC, GNU Make và thư mục build hoặc headers khớp với kernel của máy ảo.

```bash
git clone https://github.com/Hieu-Sunday/LDD_FinalProject.git
cd LDD_FinalProject
```

**Build trực tiếp trong máy ảo Linux** có sẵn kernel headers tương ứng:

```bash
make KDIR="/lib/modules/$(uname -r)/build"
```

**Build trong WSL để chạy trên QEMU:** thay `KDIR` bằng đường dẫn cây build của **kernel QEMU**. Lệnh sau tạo gói chạy test và in đường dẫn của gói trên Windows.

```bash
make bundle KDIR="/duong/dan/toi/kernel-build" &&
    wslpath -w "$PWD/sbpipe-qemu.tar.gz"
```

Trong **PowerShell**, thay đường dẫn mẫu bằng đường dẫn vừa in và `GUEST_USER` bằng tài khoản QEMU. Ví dụ dùng cổng SSH `2222` của Lab 1.

```powershell
$bundle = Join-Path $env:TEMP 'sbpipe-qemu.tar.gz'
Copy-Item -LiteralPath 'DUONG_DAN_VUA_IN' -Destination $bundle
scp -P 2222 $bundle 'GUEST_USER@127.0.0.1:./'
```

Trong **QEMU**, giải nén gói trước khi chạy test:

```bash
mkdir -p ~/modules/LDD_FinalProject
tar -xzf ~/sbpipe-qemu.tar.gz -C ~/modules/LDD_FinalProject
cd ~/modules/LDD_FinalProject
```

## 3. Chạy toàn bộ test

Từ thư mục vừa clone và build trong máy ảo, hoặc thư mục vừa giải nén trong QEMU:

```bash
cd final_suite
if lsmod | grep -q '^sbpipe '; then
    sudo rmmod sbpipe
fi

set -o pipefail
sudo bash ./run_all.sh 2>&1 | tee final_suite.log
```

Khi tất cả ca đạt, script in `PASS  ALL TESTS` và trả mã thoát `0`. Cuối lượt chạy, giữ `final_suite.log` và `dmesg_full.log` để đối chiếu kết quả.
