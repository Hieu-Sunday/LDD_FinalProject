#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CAPACITY 64

static void check(int ok, const char *message)
{
	if (!ok) {
		fprintf(stderr, "FAIL  %s\n", message);
		exit(EXIT_FAILURE);
	}
}

static void wait_for_sleep(pid_t child)
{
	const struct timespec delay = { .tv_nsec = 10000000 };
	char path[64], line[512];

	snprintf(path, sizeof(path), "/proc/%ld/stat", (long)child);

	for (int i = 0; i < 200; i++) {
		FILE *file = fopen(path, "r");
		char *end = NULL;

		if (file != NULL) {
			if (fgets(line, sizeof(line), file) != NULL)
				end = strrchr(line, ')');
			fclose(file);
		}

		if (end && end[1] == ' ' && end[2] == 'S')
			return;

		if (end && end[1] == ' ' && end[2] == 'Z')
			break;

		nanosleep(&delay, NULL);
	}

	kill(child, SIGKILL);
	waitpid(child, NULL, 0);
	check(0, "Tien trinh con phai vao trang thai cho");
}

static void check_child(pid_t child, const char *message)
{
	int status;

	check(waitpid(child, &status, 0) == child, "waitpid");
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, message);
}

static void check_poll(int fd, short expected)
{
	struct pollfd pfd = { .fd = fd, .events = POLLIN | POLLOUT };

	check(poll(&pfd, 1, 0) == 1 && pfd.revents == expected,
	      "Sai mat na POLLIN/POLLOUT");
}

static void test_poll_wakeup(int fd, short event)
{
	pid_t child = fork();
	char byte;

	check(child >= 0, "fork de test poll");

	if (child == 0) {
		struct pollfd pfd = { .fd = fd, .events = event };
		int ret = poll(&pfd, 1, 3000);

		_exit(ret == 1 && pfd.revents == event ? 0 : 1);
	}

	wait_for_sleep(child);

	if (event == POLLIN)
		check(write(fd, "A", 1) == 1, "Ghi de danh thuc POLLIN");
	else
		check(read(fd, &byte, 1) == 1, "Doc de danh thuc POLLOUT");

	check_child(child, "poll phai thuc day voi dung su kien");
}

static void handle_signal(int signal_number)
{
	(void)signal_number;
}

static void test_signal(int fd, int writing)
{
	pid_t child = fork();

	check(child >= 0, "fork de test signal");

	if (child == 0) {
		char byte = 'X';
		ssize_t ret;

		if (writing)
			ret = write(fd, &byte, 1);
		else
			ret = read(fd, &byte, 1);

		_exit(ret == -1 && errno == EINTR ? 0 : 1);
	}

	wait_for_sleep(child);
	check(kill(child, SIGUSR1) == 0, "Gui SIGUSR1");
	check_child(child, writing ? "write phai tra EINTR" : "read phai tra EINTR");
}

int main(void)
{
	struct sigaction action = { .sa_handler = handle_signal };
	char data[CAPACITY];
	int fd = open("/dev/sbpipe0", O_RDWR);

	check(fd >= 0, "Mo /dev/sbpipe0");
	sigemptyset(&action.sa_mask);
	check(sigaction(SIGUSR1, &action, NULL) == 0, "Cai dat SIGUSR1");

	check_poll(fd, POLLOUT);
	test_poll_wakeup(fd, POLLIN);
	check_poll(fd, POLLIN | POLLOUT);
	check(read(fd, data, 1) == 1 && data[0] == 'A', "Doc lai A");

	memset(data, 'X', sizeof(data));
	check(write(fd, data, sizeof(data)) == CAPACITY, "Lap day buffer");
	check_poll(fd, POLLIN);
	test_poll_wakeup(fd, POLLOUT);
	check(read(fd, data, sizeof(data)) == CAPACITY - 1, "Doc het buffer");

	puts("PASS  poll bao dung khi rong, co du lieu va day");
	puts("PASS  poll thuc day khi co du lieu hoac co cho trong");

	test_signal(fd, 0);
	puts("PASS  read dang cho tra EINTR khi nhan SIGUSR1");

	check(write(fd, data, sizeof(data)) == CAPACITY, "Lap day buffer");
	test_signal(fd, 1);
	check(read(fd, data, sizeof(data)) == CAPACITY, "Doc lai du 64 byte");
	for (int i = 0; i < CAPACITY; i++)
		check(data[i] == 'X', "Du lieu thay doi sau write bi ngat");
	puts("PASS  write dang cho tra EINTR khi nhan SIGUSR1");

	close(fd);
	return EXIT_SUCCESS;
}
