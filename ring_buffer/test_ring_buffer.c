#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void check(int condition, const char *message)
{
	if (!condition) {
		fprintf(stderr, "FAIL  %s\n", message);
		exit(EXIT_FAILURE);
	}
}

int main(void)
{
	FILE *parameter;
	unsigned int capacity;
	char input[60];
	char output[64];
	ssize_t n;
	off_t pos;
	int fd0, fd1;

	parameter = fopen("/sys/module/sbpipe/parameters/capacity", "r");
	check(parameter != NULL, "Nap module sbpipe truoc");
	check(fscanf(parameter, "%u", &capacity) == 1 && capacity == 64,
	      "Nap module voi capacity=64");
	fclose(parameter);

	fd0 = open("/dev/sbpipe0", O_RDWR);
	check(fd0 >= 0, "Mo /dev/sbpipe0");

	fd1 = open("/dev/sbpipe1", O_RDWR);
	check(fd1 >= 0, "Mo /dev/sbpipe1");
	check(write(fd1, "RIGHT", 5) == 5, "Ghi RIGHT vao sbpipe1");

	memset(input, 'A', 56);
	memcpy(input + 56, "TAIL", 4);

	check(write(fd0, input, sizeof(input)) == 60, "Ghi 60 byte");
	n = read(fd0, output, 56);
	check(n == 56 && memcmp(output, input, 56) == 0, "Doc 56 byte dau");

	/* Write position is 60, so the next 8 bytes cross the end. */
	check(write(fd0, "12345678", 8) == 8, "Ghi qua diem vong");
	n = read(fd0, output, sizeof(output));
	check(n == 12 && memcmp(output, "TAIL12345678", 12) == 0,
	      "Sai thu tu FIFO qua diem vong");
	printf("PASS  FIFO qua diem vong: %.*s\n", (int)n, output);

	n = read(fd1, output, sizeof(output));
	check(n == 5 && memcmp(output, "RIGHT", 5) == 0,
	      "Du lieu sbpipe1 bi thay doi");
	printf("PASS  Hai thiet bi doc lap: %.*s\n", (int)n, output);

	pos = lseek(fd0, 0, SEEK_SET);
	check(pos == (off_t)-1 && errno == ESPIPE, "lseek phai tra ESPIPE");
	puts("PASS  lseek tra ESPIPE");

	close(fd1);
	close(fd0);
	return EXIT_SUCCESS;
}
