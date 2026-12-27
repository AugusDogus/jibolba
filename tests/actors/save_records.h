#ifndef TESTS_ACTORS_SAVE_RECORDS_H
#define TESTS_ACTORS_SAVE_RECORDS_H
// Saves every actor of the level but the avatars and the missiles into a block of exactly the size that it asks for, restores it from there and saves it again. Prints what is wrong
// and returns the number of faults. Under AddressSanitizer a record that is too large stops the program.
int SaveRecords__Test();
#endif
