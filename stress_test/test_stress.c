#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define WRITERS 4
#define READERS 4
#define TEST_SECONDS 60
#define MAX_RECORDS (1U << 23)

struct record {
	uint32_t writer;
	uint32_t seq;
	uint8_t payload[56];
};

_Static_assert(sizeof(struct record) == 64, "Record must be 64 bytes");

struct worker {
	int fd;
	uint32_t id;
	uint32_t count;
};

static pthread_barrier_t start_barrier;
static pthread_mutex_t seen_lock = PTHREAD_MUTEX_INITIALIZER;

/* One bit per sequence number, with a separate row for each writer. */
static uint8_t seen[WRITERS][MAX_RECORDS / 8];
static uint32_t received[WRITERS];

static void check(int ok, const char *message)
{
	if (!ok) {
		fprintf(stderr, "FAIL  %s\n", message);
		exit(EXIT_FAILURE);
	}
}

static double now(void)
{
	struct timespec time;

	check(clock_gettime(CLOCK_MONOTONIC, &time) == 0, "clock_gettime");
	return (double)time.tv_sec + time.tv_nsec / 1000000000.0;
}

static void make_record(struct record *record, uint32_t writer, uint32_t seq)
{
	uint32_t value = (writer << 24) | seq;

	record->writer = writer;
	record->seq = seq;

	for (size_t i = 0; i < sizeof(record->payload); i++) {
		value = value * 1664525U + 1013904223U;
		record->payload[i] = (uint8_t)(value >> 24);
	}
}

static void *writer_thread(void *arg)
{
	struct worker *worker = arg;
	struct record record;
	double start;

	pthread_barrier_wait(&start_barrier);
	start = now();

	while (now() - start < TEST_SECONDS) {
		ssize_t n;

		check(worker->count < MAX_RECORDS, "Vuot gioi han so thu tu");
		make_record(&record, worker->id, worker->count);

		n = write(worker->fd, &record, sizeof(record));
		if (n == -1 && errno == EINTR)
			continue;

		check(n == (ssize_t)sizeof(record), "write phai ghi du 64 byte");
		worker->count++;
	}

	check(close(worker->fd) == 0, "Dong writer");
	return NULL;
}

static void *reader_thread(void *arg)
{
	struct worker *worker = arg;
	struct record record, expected;

	pthread_barrier_wait(&start_barrier);

	for (;;) {
		ssize_t n = read(worker->fd, &record, sizeof(record));
		uint8_t bit;
		uint8_t *entry;

		if (n == -1 && errno == EINTR)
			continue;
		if (n == 0)
			break;

		check(n == (ssize_t)sizeof(record), "Ban ghi doc khong du 64 byte");
		check(record.writer < WRITERS, "Ma writer khong hop le");
		check(record.seq < MAX_RECORDS, "So thu tu khong hop le");

		make_record(&expected, record.writer, record.seq);
		check(memcmp(&record, &expected, sizeof(record)) == 0,
		      "Payload sai hoac bi tron");

		bit = (uint8_t)(1U << (record.seq % 8));
		entry = &seen[record.writer][record.seq / 8];

		pthread_mutex_lock(&seen_lock);
		check((*entry & bit) == 0, "Ban ghi bi doc lap");
		*entry |= bit;
		received[record.writer]++;
		pthread_mutex_unlock(&seen_lock);

		worker->count++;
	}

	check(close(worker->fd) == 0, "Dong reader");
	return NULL;
}

int main(void)
{
	const char *path = "/dev/sbpipe0";
	pthread_t writer_ids[WRITERS], reader_ids[READERS];
	struct worker writers[WRITERS] = {0}, readers[READERS] = {0};
	uint64_t total_written = 0, total_read = 0;
	double start, elapsed;

	check(pthread_barrier_init(&start_barrier, NULL,
				   WRITERS + READERS + 1) == 0,
	      "Khoi tao barrier");

	/* Open all writers before any reader can start. */
	for (uint32_t i = 0; i < WRITERS; i++) {
		writers[i].id = i;
		writers[i].fd = open(path, O_WRONLY);
		check(writers[i].fd >= 0, "Mo writer");
	}

	for (int i = 0; i < READERS; i++) {
		readers[i].fd = open(path, O_RDONLY);
		check(readers[i].fd >= 0, "Mo reader");
		check(pthread_create(&reader_ids[i], NULL, reader_thread,
				     &readers[i]) == 0,
		      "Tao reader");
	}

	for (int i = 0; i < WRITERS; i++) {
		check(pthread_create(&writer_ids[i], NULL, writer_thread,
				     &writers[i]) == 0,
		      "Tao writer");
	}

	printf("RUN   CONC-01: %d writers, %d readers, %d s, 64 byte/record\n",
	       WRITERS, READERS, TEST_SECONDS);
	fflush(stdout);

	start = now();
	pthread_barrier_wait(&start_barrier);

	for (int i = 0; i < WRITERS; i++)
		check(pthread_join(writer_ids[i], NULL) == 0, "Join writer");
	for (int i = 0; i < READERS; i++)
		check(pthread_join(reader_ids[i], NULL) == 0, "Join reader");

	elapsed = now() - start;

	for (int i = 0; i < WRITERS; i++) {
		check(writers[i].count > 0, "Co writer chua ghi");
		check(received[i] == writers[i].count, "Sai so ban ghi cua writer");

		for (uint32_t seq = 0; seq < writers[i].count; seq++) {
			check(seen[i][seq / 8] & (1U << (seq % 8)),
			      "Thieu so thu tu trong FIFO");
		}

		printf("      Writer %d: ghi=%" PRIu32 ", nhan=%" PRIu32 "\n",
		       i, writers[i].count, received[i]);
		total_written += writers[i].count;
	}

	for (int i = 0; i < READERS; i++) {
		check(readers[i].count > 0, "Co reader chua doc");
		printf("      Reader %d: doc=%" PRIu32 "\n", i, readers[i].count);
		total_read += readers[i].count;
	}

	check(elapsed >= TEST_SECONDS, "Thoi gian chay duoi 60 giay");
	check(total_written == total_read, "Tong ghi khac tong doc");

	printf("PASS  CONC-01: %.2f s, ghi=%" PRIu64 ", doc=%" PRIu64
	       ", khong mat/lap/tron\n", elapsed, total_written, total_read);

	pthread_barrier_destroy(&start_barrier);
	pthread_mutex_destroy(&seen_lock);
	return EXIT_SUCCESS;
}
