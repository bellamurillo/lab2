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
#include <sys/types.h>
#include "dungeon_info.h"

int main(void)
{
	pid_t barbarian_id = fork();

	if (barbarian_id == 0) {
		execl("./barbarian", "barbarian", (char *) NULL);
		perror("exec barbarian failed");
		exit(1);
	}
	else if (barbarian_id < 0) {
		perror("fork babarian failed");
		return 1;
	}

	pid_t wizard_id = fork();

	if (wizard_id == 0) {
		execl("./wizard", "wizard", (char *) NULL);
		perror("exec wizard failed");
		exit(1);
	}
	else if (wizard_id < 0) {
		perror("fork wizard failed");
		return 1;
	}

	pid_t rogue_id = fork();

	if (rogue_id == 0) {
		execl("./rogue", "rogue", (char *) NULL);
		perror("exec rogue failed");
		exit(1);
	}
	else if (rogue_id < 0) {
		perror("fork rogue failed");
		return 1;
	}

	RunDungeon(wizard_id, rogue_id, barbarian_id);
}
