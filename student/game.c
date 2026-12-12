/*
 * game.c -- the launcher. You write this file.
 *
 * Creates the shared memory and the two lever semaphores, starts the
 * Barbarian, Wizard and Rogue as separate processes (fork and exec), then
 * calls RunDungeon() with their process IDs. See "The Game and the Dungeon"
 * in the README.
 *
 * Name: Isabella Murillo
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include "dungeon_info.h"
#include "dungeon_settings.h"

// creates a child process and execs one character
// returns the child's process ID, or -1 if fork fails
static pid_t start_character(const char *path, const char *name)
{
	// returns 0 in the child, the child's process ID in the parent,
	// and a negative number if it fails
	pid_t id = fork();

	if (id == 0) {
		execl(path, name, (char *) NULL);
		// only reached if exec failed
		perror("exec failed");
		_exit(1);
	}

	if (id < 0) {
		perror("fork failed");
	}

	return id;
}

int main(void)
{
	int status = 0;

	// removes names from an earlier (possibly crashed) run
	shm_unlink(dungeon_shm_name);
	sem_unlink(dungeon_lever_one);
	sem_unlink(dungeon_lever_two);

	// shared memory:
	// creates shared memory + ensures it can be read/written
	int fd = shm_open(dungeon_shm_name, O_CREAT | O_RDWR, 0600);
	if (fd == -1) {
		perror("shm_open");
		return 1;
	}

	// sets segment size + closes fd if fails
	if (ftruncate(fd, sizeof(struct Dungeon)) == -1) {
		perror("ftruncate");
		close(fd);
		shm_unlink(dungeon_shm_name);
		return 1;
	}

	// maps shared memory
	struct Dungeon *d = mmap(
		NULL,
		sizeof(struct Dungeon),
		PROT_READ | PROT_WRITE,
		MAP_SHARED,
		fd,
		0
	);

	// returns message if map fails
	if (d == MAP_FAILED) {
		perror("mmap");
		close(fd);
		shm_unlink(dungeon_shm_name);
		return 1;
	}

	close(fd);

	// levers are created BEFORE the characters start, so a character's
	// sem_open can never run before the semaphore exists
	sem_t *lever_one = sem_open(
		dungeon_lever_one, O_CREAT | O_EXCL, 0600, 1
	);
	if (lever_one == SEM_FAILED) {
		perror("sem_open lever one");
		munmap(d, sizeof(struct Dungeon));
		shm_unlink(dungeon_shm_name);
		return 1;
	}

	sem_t *lever_two = sem_open(
		dungeon_lever_two, O_CREAT | O_EXCL, 0600, 1
	);
	if (lever_two == SEM_FAILED) {
		perror("sem_open lever two");
		sem_close(lever_one);
		sem_unlink(dungeon_lever_one);
		munmap(d, sizeof(struct Dungeon));
		shm_unlink(dungeon_shm_name);
		return 1;
	}

	// starts the three characters
	pid_t barbarian_id = start_character("./barbarian", "barbarian");
	pid_t wizard_id = -1;
	pid_t rogue_id = -1;

	if (barbarian_id > 0) {
		wizard_id = start_character("./wizard", "wizard");
	}
	if (wizard_id > 0) {
		rogue_id = start_character("./rogue", "rogue");
	}

	if (rogue_id > 0) {
		// the id parent stores childs process ID
		// dungeon starts! (called exactly once)
		RunDungeon(wizard_id, rogue_id, barbarian_id);
	} else {
		status = 1;
	}

	// characters should have exited on their own when the dungeon ended;
	// this stops any that are still waiting (e.g. the dungeon never
	// started) and reaps all of them so none are left behind
	pid_t ids[3] = {barbarian_id, wizard_id, rogue_id};
	for (int i = 0; i < 3; i++) {
		if (ids[i] > 0) {
			kill(ids[i], SIGTERM);
			waitpid(ids[i], NULL, 0);
		}
	}

	// cleans up names
	sem_close(lever_one);
	sem_close(lever_two);
	sem_unlink(dungeon_lever_one);
	sem_unlink(dungeon_lever_two);

	munmap(d, sizeof(struct Dungeon));
	shm_unlink(dungeon_shm_name);
	return status;
}