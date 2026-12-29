#ifndef BP3_RANDOM_H
#define BP3_RANDOM_H

void bp3_srand(unsigned int seed);
int  bp3_rand(void);
unsigned int bp3_rand_state(void); // 2026-12-29 A state given to bp3_srand() resumes the sequence

#define BP3_RAND_MAX 32767

#endif