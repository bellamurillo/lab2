---
# WHO THIS IS. Fill both in before you submit.
#
# This repository is PRIVATE: you and I are the only people who can read it.
# I need these two lines to put your grade in Canvas against the right person:
# GitHub knows you as a username, Canvas knows you as a student, and this is
# the only place those two meet. A blank or wrong ID means a grade that lands
# on nobody, and I have to come find you to fix it.
name: Isabella Murillo
student_id: 033124037
---

# The Dungeon: writeup

Four questions, 90 points. A few paragraphs each is plenty. Code snippets from
your own programs are welcome, and often the clearest answer. Write in your
own words: I am grading whether you can explain the mechanism, not whether you
can restate the README.

---

## 1. One struct, four processes (25 points)

Your four programs are separate processes with separate address spaces. Yet
when the Barbarian writes `attack`, the dungeon sees it.

Walk through how that happens in *your* code. Which process creates the shared
memory, and with which calls? Which calls does every other process make, and
which does it skip? What does `mmap` give back, and why can you use it as a
`struct Dungeon *`?

Then: `wizard.spell` holds 100 characters. What would happen to the rest of
the struct if the Wizard copied a longer string into it, and why would no
error appear at the moment of the copy?

<!-- your answer -->
Each process does have its own address space, yet mmap mpas the shared memory into each of them. In the game.c file, shm_open is called and both O_CREAT and O_RDWR create the named segment part. All of this is sizes the dungeon through ftruncate. The other processes, or the characters: barbarian, wizard, and rogue, all call shm_open without needing O_CREAT because it is preexisting. This brings them straight to mmap. 'mmap' gives back the address where the segment starts and it retursn void * because it's assigned to struct Dungeon *. You can use it because the struct layout itself is fixed by the dungeon_info.h. The dungeon is able to see this because of the MAP_SHARED where the addresses memory is the same.

If the wizard copied a string greated than 100 characters, an error would appear because C has no bounds checking it. A longer string would keep writing into those fields. No error would appear because each byte is written inside the map, meaning the hardware wouldnt be able to see this bug. The decode_spell helps avoid this because it leaves room for the '\0'.

---

## 2. The signal and the sleeping process (20 points)

Your characters spend nearly all their time waiting. Describe exactly what one
of your characters is doing while it waits, and what happens, step by step,
when the dungeon's signal arrives.

Your handler runs *instead of* the code that was waiting. What does
`SA_RESTART` change about that? What could go wrong if a handler is still
running when the next signal arrives?

<!-- your answer -->
A waiting character repeats its cycle of checking for a dungeon and then running, simply waiting for it's turn before a semaphore is flagged. Nanosleep is also used so that it is not hogging the CPU. When the sginal arrives, the dungeon_signal is sent by the dungeon to that PID. The kernel will run handle_turn whenevr it is their turn. The handler will set my_turn = 1 and is a volatile_sig_atomic_t because it's the only one that can be written. The interrupted code starts up again and clears a path for the work to be done. 

What changes when 'SA_RESTART' is brought up is that the code would have to retry withou it. The kernel would automatically resteart the code and never see the interruption at all. If the handler is still running when the next signal arrives, then only one is delivered and a turn gets lost. 

---

## 3. Holding the door (30 points)

Trace the treasure room from the moment the dungeon sends `SEMAPHORE_SIGNAL` to
the moment the door closes. For each semaphore, give its value at each step and
say which process changed it, with which call.

Then answer both:

- What would the dungeon have seen if one of your characters posted its lever
  too early, before the Rogue had all four letters?
- What would it have seen if neither ever posted?

*"I called `sem_wait` and then `sem_post`" earns very little here.* Show the
sequence, and who is waiting on whom.

<!-- your answer -->
The dungeon will send the 'SEMAPHORE_SIGNAL' to each character and the handler sets a semaphore_turn = 1, here both levers are at 1. The barbarian runs sem_wait(lever_one) and lever one gets changed to 0 by the barbarian. The wizard does the same with the second lever. IN that time, the door gets held and the barbarian and wizard are now waiting on the rogue. The dungeon places treasure[i] one at a time and the rogue copies each letter into spoils[i] where no semaphore changes. The rogue writes spoils[3] and in their loops is when it would be noticed. Each holder will then excute sem_post where both levers become 1. When the dungeon sees this, they are back at 1 and the rogue is out because it had all four of the letters. 

If the characters were posting its lever too early then the dungeon is checking while the door is still open. The dungeon would basically see if the door is no longer held and you would lose the treasure and the doors being open. If it was never posted, the levers are at 0 and the doors stay closed. The rogue becomes locked inside.

---

## 4. The race at the start (15 points)

`game` creates the shared memory, starts three processes, and then the dungeon
starts. If one of those processes reads `dungeon->running` before the dungeon
has set it, it sees `false`.

What does *your* code do in that window? Describe one ordering of events in
which a launcher like yours could lose the whole run, and say what in your code
prevents it, or admit that nothing does.

<!-- your answer -->
In that time, my characters install its signal handlers, opens it, and maps the shared memory. It will run (!dungeon->running) and nanosleep() so that it waits for the runing to be true until it can enter the dungeon itself. The handlers are installed first so that the signal of the handlers lets them know that the characters arrive early. The game itself has a shared memory before the first fork so that ta character cant fail to open them. My code however, can clear its memory for a new run. 

---

## Sources

If you used anything beyond the README, the OSTEP chapters and the manual
pages, such as a blog post, a classmate you talked it through with, or an AI
assistant that explained a concept, list it here. Citing is never penalised. Not citing
is.

<!-- your sources -->
I used ChatGPT and some help from geeksforgeeks
