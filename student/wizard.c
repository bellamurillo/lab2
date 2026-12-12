/*
 * wizard.c -- the Wizard. You write this file.
 *
 * The Wizard decodes the barrier's Caesar cipher into its spell when the dungeon signals it.
 * See "The three classes" in the README.
 *
 * Name: Isabella Murillo
 */
#include <stdio.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <stddef.h>
#include <errno.h>
#include <semaphore.h>
#include "dungeon_settings.h"
#include "dungeon_info.h"

static volatile sig_atomic_t my_turn = 0;

// handler function
static void handle_turn(int signal_number) {
	(void)signal_number;
	my_turn = 1;
}

static volatile sig_atomic_t semaphore_turn = 0;

static void handle_semaphore(int signal_number)
{
	(void)signal_number;
	semaphore_turn = 1;
}

//decoding the cipher to output + leaving room for the end
// cipher_size bounds how much of the cipher we are allowed to read
static void decode_spell(const char *cipher, size_t cipher_size,
                         char *output, size_t output_size)
{
	if (output_size == 0) {
		return;
	}

	output[0] = '\0';

	if (cipher_size == 0 || cipher[0] == '\0') {
		return;
	}

	// first character is the key; reduce it so it is a shift of 0-25
	int shift = (unsigned char)cipher[0] % 26;
	size_t out = 0;

	for (size_t in = 1;
	     in < cipher_size && cipher[in] != '\0' && out + 1 < output_size;
	     in++) {
		char c = cipher[in];

		// each letter shifts within its own case, wrapping around
		if (c >= 'A' && c <= 'Z') {
			c = 'A' + (c - 'A' + 26 - shift) % 26;
		} else if (c >= 'a' && c <= 'z') {
			c = 'a' + (c - 'a' + 26 - shift) % 26;
		}
		// anything that is not a letter is copied unchanged

		output[out++] = c;
	}

	output[out] = '\0';
}

// decodes the barrier's spell if the dungeon has signaled us
static void service_turn(struct Dungeon *dungeon)
{
	if (my_turn) {
		my_turn = 0;

		decode_spell(
			dungeon->barrier.spell,
			sizeof(dungeon->barrier.spell),
			dungeon->wizard.spell,
			sizeof(dungeon->wizard.spell)
		);
	}
}

// waits on the semaphore with sem_wait; a signal interrupts it with EINTR,
// so we answer the dungeon's signal and then go back to waiting
static int wait_for_semaphore(sem_t *sem, struct Dungeon *dungeon)
{
	while (sem_wait(sem) == -1) {
		if (errno != EINTR) {
			return -1;
		}

		service_turn(dungeon);
	}

	return 0;
}

int main(void)
{
	// handlers are installed FIRST so no signal can arrive before we
	// can handle it
	struct sigaction action = {0};
	action.sa_handler = handle_turn;
	action.sa_flags = SA_RESTART;
	sigemptyset(&action.sa_mask);

	if (sigaction(DUNGEON_SIGNAL, &action, NULL) == -1) {
		perror("sigaction");
		return 1;
	}

	action.sa_handler = handle_semaphore;

	if (sigaction(SEMAPHORE_SIGNAL, &action, NULL) == -1) {
		perror("sigaction semaphore");
		return 1;
	}

	int fd = shm_open(dungeon_shm_name, O_RDWR, 0600);
	if (fd == -1) {
		perror("shm_open");
		return 1;
	}

	// maps shared memory
	struct Dungeon *dungeon = mmap(
		NULL,
		sizeof(struct Dungeon),
		PROT_READ | PROT_WRITE,
		MAP_SHARED,
		fd,
		0
	);

	// returns message if map fails
	if (dungeon == MAP_FAILED) {
		perror("mmap");
		close(fd);
		return 1;
	}

	close(fd);

	// checks for failure
	sem_t *lever = sem_open(dungeon_lever_two, 0);
	if (lever == SEM_FAILED) {
		perror("sem_open lever two");
		munmap(dungeon, sizeof(struct Dungeon));
		return 1;
	}

	struct timespec delay = {0, 1000000};
	int status = 0;

	// fresh shared memory reads running == false, so wait for the dungeon
	// to START before waiting for it to finish
	while (!dungeon->running) {
		nanosleep(&delay, NULL);
	}

	while (dungeon->running) {
		service_turn(dungeon);

		if (semaphore_turn) {
			semaphore_turn = 0;

			// hold the lever (sem_wait answers signals if interrupted)
			if (wait_for_semaphore(lever, dungeon) == -1) {
				perror("sem_wait");
				status = 1;
				break;
			}

			// keep holding until the Rogue has all four letters
			while (dungeon->running && dungeon->spoils[3] == '\0') {
				service_turn(dungeon);
				nanosleep(&delay, NULL);
			}

			// we only get here with the lever held, so release it
			if (sem_post(lever) == -1) {
				perror("sem_post");
				status = 1;
				break;
			}
		}

		nanosleep(&delay, NULL);
	}

	// cleanup runs on every exit path
	sem_close(lever);
	munmap(dungeon, sizeof(struct Dungeon));
	return status;
}