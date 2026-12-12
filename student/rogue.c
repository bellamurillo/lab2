/*
 * rogue.c -- the Rogue. You write this file.
 *
 * The Rogue searches for the lock angle, and later fetches the treasure.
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

	struct timespec delay = {0, 1000000};

	// fresh shared memory reads running == false, so wait for the dungeon
	// to START before waiting for it to finish
	while (!dungeon->running) {
		nanosleep(&delay, NULL);
	}

	while (dungeon->running) {
		if (my_turn) {
			my_turn = 0;

			// binary search over the lock angle range
			float low = 0.0f;
			float high = MAX_PICK_ANGLE;

			while (dungeon->running && dungeon->trap.locked) {
				float guess = (low + high) / 2.0f;

				// 't' is a character the dungeon never uses, so we can
				// tell its new answer from the old one
				dungeon->trap.direction = 't';
				dungeon->rogue.pick = guess;

				while (dungeon->running &&
				       dungeon->trap.direction == 't') {
					nanosleep(&delay, NULL);
				}

				if (!dungeon->running || !dungeon->trap.locked) {
					break;
				}

				if (dungeon->trap.direction == 'u') {
					low = guess;
				} else if (dungeon->trap.direction == 'd') {
					high = guess;
				} else if (dungeon->trap.direction == '-') {
					break;
				}
			}
		}

		if (semaphore_turn) {
			semaphore_turn = 0;

			// copies each treasure letter into spoils as it appears
			for (int i = 0; i < 4 && dungeon->running; i++) {
				while (dungeon->running &&
				       dungeon->treasure[i] == '\0') {
					nanosleep(&delay, NULL);
				}

				if (dungeon->running) {
					dungeon->spoils[i] = dungeon->treasure[i];
				}
			}
		}

		nanosleep(&delay, NULL);
	}

	munmap(dungeon, sizeof(struct Dungeon));
	return 0;
}