#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void check(int ok, const char *message)
{
	if (!ok) {
		fprintf(stderr, "FAIL  %s\n", message);
		exit(EXIT_FAILURE);
	}
}

int main(void)
{
	char initial[60], input[80], output[64];
	ssize_t n;
	int fd;

	fd = open("/dev/sbpipe0", O_RDWR | O_NONBLOCK);
	check(fd >= 0, "Mo /dev/sbpipe0");

	memset(initial, 'A', sizeof(initial));
	memset(input, 'B', sizeof(input));

	check(write(fd, initial, sizeof(initial)) == 60, "Ghi truoc 60 byte");

	n = write(fd, input, sizeof(input));
	check(n == 4, "Ghi 80 byte khi con 4 cho phai tra ve 4");

	n = read(fd, output, sizeof(output));
	check(n == 64, "FIFO phai co du 64 byte");
	check(memcmp(output, initial, 60) == 0, "Sai 60 byte da co");
	check(memcmp(output + 60, input, 4) == 0, "Sai 4 byte moi");

	puts("PASS  Ghi 80 byte khi con 4 cho: write tra 4, FIFO dung");
	close(fd);
	return EXIT_SUCCESS;
}
