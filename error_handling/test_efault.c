#define _DEFAULT_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CAPACITY 64

static void check(int ok, const char *message)
{
	if (!ok) {
		fprintf(stderr, "FAIL  %s\n", message);
		exit(EXIT_FAILURE);
	}
}

int main(void)
{
	FILE *parameter;
	unsigned int capacity;
	long page_size;
	size_t map_size;
	char *pages, *edge;
	char padding[58];
	char output[CAPACITY];
	ssize_t n;
	int fd;

	parameter = fopen("/sys/module/sbpipe/parameters/capacity", "r");
	check(parameter != NULL, "Nap module sbpipe truoc");
	check(fscanf(parameter, "%u", &capacity) == 1 && capacity == CAPACITY,
	      "Nap module voi capacity=64");
	fclose(parameter);

	fd = open("/dev/sbpipe0", O_RDWR | O_NONBLOCK);
	check(fd >= 0, "Mo /dev/sbpipe0");

	page_size = sysconf(_SC_PAGESIZE);
	check(page_size > 0, "Lay kich thuoc trang");
	map_size = 2 * (size_t)page_size;

	pages = mmap(NULL, map_size, PROT_READ | PROT_WRITE,
		     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(pages != MAP_FAILED, "mmap hai trang");
	check(mprotect(pages + page_size, (size_t)page_size, PROT_NONE) == 0,
	      "mprotect trang thu hai");

	edge = pages + page_size - 2;
	memcpy(edge, "XY", 2);

	/* A failed write must leave KEEP as the only data in the FIFO. */
	check(write(fd, "KEEP", 4) == 4, "Ghi KEEP");
	n = write(fd, edge, 4);
	check(n == -1 && errno == EFAULT, "write phai tra EFAULT");

	n = read(fd, output, sizeof(output));
	check(n == 4 && memcmp(output, "KEEP", 4) == 0,
	      "write loi da lam thay doi FIFO");
	puts("PASS  write tra EFAULT, FIFO van chua KEEP");

	/* Move both positions from 4 to 62, then write across the end. */
	memset(padding, 'A', sizeof(padding));
	check(write(fd, padding, sizeof(padding)) == 58, "Ghi 58 byte dem");
	check(read(fd, output, sizeof(output)) == 58, "Doc 58 byte dem");
	check(write(fd, "DATA", 4) == 4, "Ghi DATA qua diem vong");

	n = read(fd, edge, 4);
	check(n == -1 && errno == EFAULT, "read phai tra EFAULT");

	n = read(fd, output, sizeof(output));
	check(n == 4 && memcmp(output, "DATA", 4) == 0,
	      "read loi da lam mat hoac thay doi du lieu");
	puts("PASS  read tra EFAULT, doc lai du DATA qua diem vong");

	munmap(pages, map_size);
	close(fd);
	return EXIT_SUCCESS;
}
