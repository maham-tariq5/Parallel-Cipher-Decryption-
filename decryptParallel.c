#define _POSIX_C_SOURCE 199309L
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MSG_LEN 255
#define MAX_LETTERS 11
#define MAX_BATCH_MSGS 100

// tags
#define TAG_REQUEST 1
#define TAG_RESULT  2
#define TAG_WORK    3
#define TAG_STOP    4

char **dictionary = NULL; // initializing to NULL
int dict_size = 0; // tracker for valid words in dict 

// Global Worker Result Buffers
char **worker_results = NULL;
int worker_results_cap = 0;
int worker_results_count = 0;

// Helper callback for sorting
int compare_words(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

// // loading and sorting txt file like in serial version
void load_dictionary_from_buffer(char *buffer) {
    int capacity = 50000;
    dictionary = malloc(capacity * sizeof(char *));
    
    // Parse the single giant buffer into individual words
    char *token = strtok(buffer, " \t\n\r");
    while (token != NULL) {
        if (dict_size >= capacity) {
            capacity *= 2;
            dictionary = realloc(dictionary, capacity * sizeof(char *));
        }
        char *new_word = malloc(strlen(token) + 1);
        strcpy(new_word, token);
        dictionary[dict_size++] = new_word;
        token = strtok(NULL, " \t\n\r");
    }
    qsort(dictionary, dict_size, sizeof(char *), compare_words);
}

// from serial version
int is_valid_word(char *word) {
    return bsearch(&word, dictionary, dict_size, sizeof(char *), compare_words) != NULL;
}
// from serial version
int build_letter_set(const char *ciphertext, char *letter_set, int *set_size) {
    int len = strlen(ciphertext);
    *set_size = 0;

    for (int i = 0; i < len; i++) {
        if (ciphertext[i] == ' ') continue;
        
        int found = 0;
        for (int j = 0; j < *set_size; j++) {
            if (letter_set[j] == ciphertext[i]) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (*set_size < MAX_LETTERS) {
                letter_set[(*set_size)++] = ciphertext[i];
            } else {
                return 1;
            }
        }
    }
    letter_set[*set_size] = '\0';
    return 0;
}

// helper from serial verison
void swap(char *a, char *b) {
    char temp = *a;
    *a = *b;
    *b = temp;
}

//Tests single key to see if it gives valid word  from serial program
void test_key(char *guess_key, const char *letter_set, int set_size, const char *ciphertext) {
    char plaintext[MAX_MSG_LEN + 1];
    int len = strlen(ciphertext);
    
    for (int i = 0; i < len; i++) {
        if (ciphertext[i] == ' ') {
            plaintext[i] = ' '; 
        } else {
            for (int j = 0; j < set_size; j++) {
                if (letter_set[j] == ciphertext[i]) {
                    plaintext[i] = guess_key[j];
                    break;
                }
            }
        }
    }
    plaintext[len] = '\0';
    
    char temp[MAX_MSG_LEN + 1];
    strcpy(temp, plaintext); 
    
    int all_valid = 1;
    char *token = strtok(temp, " ");
    while (token != NULL) {
        if (!is_valid_word(token)) {
            all_valid = 0;
            break;
        }
        token = strtok(NULL, " ");
    }
    
    // check if every word in the decrypted candidate is found in the dictionary
    if (all_valid == 1) {
        // Check if the array of stored results has run out of allocated space
        if (worker_results_count >= worker_results_cap) {
            
            // If capacity is 0, initialize it to 10 slots. Otherwise, double the existing capacity.
            if (worker_results_cap == 0) {
                worker_results_cap = 10;
            } else {
                worker_results_cap *= 2; 
            }
            // allocate more memory 
            worker_results = realloc(worker_results, worker_results_cap * sizeof(char *));
            // Allocate for each newly created string pointer
            for(int i = worker_results_count; i < worker_results_cap; i++) {
                worker_results[i] = malloc(256);
            }
        }
        strcpy(worker_results[worker_results_count], plaintext); // copying into buffer 
        worker_results_count++;
    }
}

// Recursively checks n! keys and tracks how many were tested
void recursive_check(int n, int size, char *candidate, const char *letter_set, const char *ciphertext, long *keys_tested) {
    if (n == 1) {
        test_key(candidate, letter_set, size, ciphertext);
        (*keys_tested)++; // Increment the keys counter on every permutation test
        return;
    }
    for (int i = 0; i < n; i++) {
        recursive_check(n - 1, size, candidate, letter_set, ciphertext, keys_tested);
        if (n % 2 == 1) {
            swap(&candidate[0], &candidate[n - 1]);
        } else {
            swap(&candidate[i], &candidate[n - 1]);
        }
    }
}

// It repeatedly asks the manager for a ciphertext, decrypts it, 
// sends the valid plaintexts back, and tracks its own performance metrics.
void worker_logic(double *busy_time, int *my_msgs, long *my_keys) {
    // initializing all to 0
    *busy_time = 0.0;
    *my_msgs = 0;
    *my_keys = 0;
    
    char work_buf[256];
    MPI_Status status;
    // setting up buffer for out going results
    worker_results_cap = 10;
    worker_results = malloc(worker_results_cap * sizeof(char *));
    
    for (int i = 0; i < worker_results_cap; i++) worker_results[i] = malloc(256);
    worker_results_count = 0; // Starts at 0 for first request

    // communication loop 
    while (1) {
        // Send req indicating how many valid solutions were found
        MPI_Send(&worker_results_count, 1, MPI_INT, 0, TAG_REQUEST, MPI_COMM_WORLD);
        
        // Send result message per valid decryption
        for (int i = 0; i < worker_results_count; i++) {
            MPI_Send(worker_results[i], 256, MPI_CHAR, 0, TAG_RESULT, MPI_COMM_WORLD);
        }
        worker_results_count = 0; // reset counter

        // Receive next task or stop signal
        MPI_Recv(work_buf, 256, MPI_CHAR, 0, MPI_ANY_TAG, MPI_COMM_WORLD, &status);

        if (status.MPI_TAG == TAG_STOP) {
            break;
        } else if (status.MPI_TAG == TAG_WORK) {
            (*my_msgs)++; 
            
            double t_start = MPI_Wtime(); // Start clock for computation 
            
            //find exactly which unique letters need to be scrambled
            char letter_set[MAX_LETTERS + 1] = {0};
            int set_size = 0;
            build_letter_set(work_buf, letter_set, &set_size);
            
            // initialize
            char candidate_key[MAX_LETTERS + 1];
            strcpy(candidate_key, letter_set);
            
            // call function to gen every n!
            long keys_tested_this_round = 0;
            recursive_check(set_size, set_size, candidate_key, letter_set, work_buf, &keys_tested_this_round);
            *my_keys += keys_tested_this_round; // update total # of keys checked
            
            double t_end = MPI_Wtime(); // End the clock for computation
            *busy_time += (t_end - t_start);
        }
    }

    // Cleaning up memory 
    for (int i = 0; i < worker_results_cap; i++) free(worker_results[i]);
    free(worker_results);
}

// Distributes tasks, receives and buffers results
void manager_logic(char batch[][256], int msg_count, int num_procs, char **manager_results, int *manager_results_count) {
    
    int active_workers = num_procs - 1;
    int next_msg = 0;
    MPI_Status status;
    
    // track which batch each worker is currently decrypting.
    int *worker_current_msg = malloc(num_procs * sizeof(int));
    for(int i = 0; i < num_procs; i++) worker_current_msg[i] = -1;

    // Keep dispatching and receiving until all workers have been safely shut down
    while (active_workers > 0) {
        int count = 0;
        
        // Wait for a request from any worker that is ready for a new job.
        MPI_Recv(&count, 1, MPI_INT, MPI_ANY_SOURCE, TAG_REQUEST, MPI_COMM_WORLD, &status);
        int source = status.MPI_SOURCE;
        int msg_idx = worker_current_msg[source];
        
        // collect and buffer its results
        if (msg_idx != -1) {
            if (count == 0) {
                // Worker found zero valid words for this message
                sprintf(manager_results[*manager_results_count], "%d: NONE", msg_idx + 1);
                (*manager_results_count)++;
            } else {
                char res_buf[256];
                for (int i = 0; i < count; i++) {
                    // Worker found valid words
                    MPI_Recv(res_buf, 256, MPI_CHAR, source, TAG_RESULT, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                    sprintf(manager_results[*manager_results_count], "%d: %s", msg_idx + 1, res_buf);
                    (*manager_results_count)++;
                }
            }
        }
        
        // Send next work or stop 
        if (next_msg < msg_count) {
            MPI_Send(batch[next_msg], 256, MPI_CHAR, source, TAG_WORK, MPI_COMM_WORLD);
            worker_current_msg[source] = next_msg;
            next_msg++;
        } else {
            MPI_Send(NULL, 0, MPI_CHAR, source, TAG_STOP, MPI_COMM_WORLD);
            worker_current_msg[source] = -1;
            active_workers--;
        }
    }
    free(worker_current_msg); // clean up
}

int main(int argc, char *argv[]) {
    
    MPI_Init(&argc, &argv); // initialize mpi 
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank); // get id 
    MPI_Comm_size(MPI_COMM_WORLD, &size); // get how many processes

    // safety checks for errors 
    if (size < 2) {
        if (rank == 0) fprintf(stderr, "Requires 1 manager and at least 1 worker.\n");
        MPI_Finalize();
        return 1;
    }

    if (argc != 3) {
        if (rank == 0) fprintf(stderr, "Usage: mpirun -n <p> %s <batchFile> <wordList>\n", argv[0]);
        MPI_Finalize();
        return 1;
    }

    // ranks wait till their all at same place 
    MPI_Barrier(MPI_COMM_WORLD);
    
    double start_time = MPI_Wtime(); // start clock 

    
    int dict_filesize = 0;
    char *dict_buffer = NULL;

    // rank 0 reads file 
    if (rank == 0) {
        FILE *f = fopen(argv[2], "r");
        if (!f) { fprintf(stderr, "Error opening wordlist\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
        fseek(f, 0, SEEK_END);
        dict_filesize = ftell(f);
        fseek(f, 0, SEEK_SET);
        dict_buffer = malloc(dict_filesize + 1);
        fread(dict_buffer, 1, dict_filesize, f);
        dict_buffer[dict_filesize] = '\0';
        fclose(f);
    }
    // rank 0 shares what it read to other workers
    MPI_Bcast(&dict_filesize, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0) dict_buffer = malloc(dict_filesize + 1);
    
    MPI_Bcast(dict_buffer, dict_filesize + 1, MPI_CHAR, 0, MPI_COMM_WORLD);
    // Every rank parses the broadcasted text
    load_dictionary_from_buffer(dict_buffer);
    free(dict_buffer); 

    char batch[MAX_BATCH_MSGS][256];
    int msg_count = 0;

    // Allocate manager buffers for printing at the end
    char **manager_results = NULL;
    int manager_results_count = 0;
    
    // only rank 0 reads 
    if (rank == 0) {
        manager_results = malloc(10000 * sizeof(char*)); 
        for(int i = 0; i < 10000; i++) manager_results[i] = malloc(256);
        
        FILE *batch_file = fopen(argv[1], "r");
        if (!batch_file) { 
            fprintf(stderr, "Error opening batch\n"); 
            MPI_Abort(MPI_COMM_WORLD, 1); 
        }
        while (fgets(batch[msg_count], 256, batch_file) && msg_count < MAX_BATCH_MSGS) {
            size_t len = strlen(batch[msg_count]);
            if (len > 0 && batch[msg_count][len - 1] == '\n') {
                batch[msg_count][len - 1] = '\0';
            }
            msg_count++;
        }
        fclose(batch_file);
    }

    // tracking for stats 
    double my_busy = 0.0;
    int my_msgs = 0;
    long my_keys = 0;

    // Rank 0 manages the queue, all other ranks do the work 
    if (rank == 0) {
        manager_logic(batch, msg_count, size, manager_results, &manager_results_count);
    } else {
        worker_logic(&my_busy, &my_msgs, &my_keys);
    }

    
    int *all_msgs = NULL;
    long *all_keys = NULL;
    double *all_busy_times = NULL;
    
    // allocateon the manager to receive the incoming stats from all workers
    if (rank == 0) {
        all_msgs = malloc(size * sizeof(int));
        all_keys = malloc(size * sizeof(long));
        all_busy_times = malloc(size * sizeof(double));
    }

    // Gather statistics from all ranks 
    MPI_Gather(&my_msgs, 1, MPI_INT, all_msgs, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Gather(&my_keys, 1, MPI_LONG, all_keys, 1, MPI_LONG, 0, MPI_COMM_WORLD);
    MPI_Gather(&my_busy, 1, MPI_DOUBLE, all_busy_times, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double end_time = MPI_Wtime();
    double elapsed = end_time - start_time;
    double max_elapsed = 0.0;
    
    // Find the longest single elapsed time
    MPI_Reduce(&elapsed, &max_elapsed, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    // all the printing logic 
    if (rank == 0) {
        double min_busy = all_busy_times[1];
        double max_busy = all_busy_times[1];
        
        for (int i = 1; i < size; i++) {
            if (all_busy_times[i] < min_busy) min_busy = all_busy_times[i];
            if (all_busy_times[i] > max_busy) max_busy = all_busy_times[i];
        }
        
        //  Per-Rank Statistics
        for (int i = 0; i < size; i++) {
            fprintf(stderr,"RANK: %d MESSAGES: %d KEYS: %ld BUSY: %.3f\n", i, all_msgs[i], all_keys[i], all_busy_times[i]);
        }
        
        // Global Timings
        fprintf(stderr,"BUSY_MIN: %.3f\n", min_busy);
        fprintf(stderr,"BUSY_MAX: %.3f\n", max_busy);
        fprintf(stderr,"TIME: %.3f\n", max_elapsed);
        
        //  Decryption Results
        for (int i = 0; i < manager_results_count; i++) {
            printf("%s\n", manager_results[i]);
        }
        
        // Cleanup Manager memory
        for(int i = 0; i < 10000; i++) free(manager_results[i]);
        free(manager_results);
        free(all_msgs);
        free(all_keys);
        free(all_busy_times);
    }

    // Free dictionary on all ranks
    for (int i = 0; i < dict_size; i++) free(dictionary[i]);
    free(dictionary);

    MPI_Finalize();
    return 0;
}