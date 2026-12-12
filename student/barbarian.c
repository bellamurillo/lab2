/*
 * barbarian.c -- the Barbarian. You write this file.
 *
 * The Barbarian copies the enemy's health into its attack when the dungeon signals it.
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

static volatile sig_atomic_t attacking = 0;

static void handle_semaphore(int signal_number)
{
	(void)signal_number;
	semaphore_turn = 1;
}

// copies the enemy's health into the attack if the dungeon signaled us
static void service_turn(struct Dungeon *dungeon)
{
	if (my_turn) {
		my_turn = 0;
		attacking = 1;
	}

	if (attacking) {
		dungeon->barbarian.attack = dungeon->enemy.health;
	}
}

// waits on the semaphore with sem_wait + a signal interrupts it with EINTR,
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
	// can handle it (the default action would kill this process)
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

	// shared memory:
	// opens the shared memory game created + ensures it can be read/written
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
	sem_t *lever = sem_open(dungeon_lever_one, 0);  /* Barbarian */
	if (lever == SEM_FAILED) {
		perror("sem_open lever one");
		munmap(dungeon, sizeof(struct Dungeon));
		return 1;
	}

	// barbarians action -> stops when dungeon ends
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