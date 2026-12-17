#define _POSIX_C_SOURCE 199309L 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_MSG_LEN 255
#define MAX_LETTERS 11
#define MAX_BATCH_MSGS 100


char **dictionary = NULL; // initializing to NULL
int dict_size = 0; // tracker for valid words in dict 


// helper call back function 
int compare_words(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

// loading and sorting txt file
void load_dictionary(const char *filename) {
    
    // open file and do error check 
    FILE *file = fopen(filename, "r");
    if (!file) {
        fprintf(stderr, "Error: Cannot open word list %s\n", filename);
        exit(1);
    }
    // setting cap to big num to avoid resizing array on every word
    int capacity = 50000;
    dictionary = malloc(capacity * sizeof(char *));
    
    char buffer[MAX_MSG_LEN + 1]; // temp for reading words 

    // read the file 
    while (fscanf(file, "%255s", buffer) == 1) {
        if (dict_size >= capacity) { // if array full then allocate more memory 
            capacity *= 2;
            dictionary = realloc(dictionary, capacity * sizeof(char *));
        }
        // Duplicate the string into our array
        char *new_word = malloc(strlen(buffer) + 1);
        strcpy(new_word, buffer);
        dictionary[dict_size++] = new_word; // save word and increase count
    }
    fclose(file);
    
    // sort the dict using compare helper 
    qsort(dictionary, dict_size, sizeof(char *), compare_words);
}

// helper function checking if a word is in the dict 
int is_valid_word(char *word) {
    return bsearch(&word, dictionary, dict_size, sizeof(char *), compare_words) != NULL;
}

// same function used in encrypt 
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

// helper function 
void swap(char *a, char *b) {
    char temp = *a;
    *a = *b;
    *b = temp;
}

// Tests single key to see if it gives valid word 
void test_key(char *guess_key, const char *letter_set, int set_size, 
                    const char *ciphertext, int msgIndex, int *valid_count) {
    
    char plaintext[MAX_MSG_LEN + 1]; // hold decrypted 
    int len = strlen(ciphertext); // len of cipher
    
    // Decrypt the ciphertext 
    for (int i = 0; i < len; i++) {
        if (ciphertext[i] == ' ') {
            plaintext[i] = ' '; 
        } else {
            // Find where this char is in letter set
            for (int j = 0; j < set_size; j++) {
                if (letter_set[j] == ciphertext[i]) {
                    // Swap it with the letter at guessed spot 
                    plaintext[i] = guess_key[j];
                    break;
                }
            }
        }
    }
    plaintext[len] = '\0';
    
    // make copy of what strtok gives 
    char temp[MAX_MSG_LEN + 1];
    strcpy(temp, plaintext); 
    
    int all_valid = 1; // assume valid word 
    char *token = strtok(temp, " ");  // chunk first word until u see space
    
    // checking if valid word 
    while (token != NULL) {
        if (!is_valid_word(token)) {
            all_valid = 0;
            break; // stop checking if invalid word 
        }
        token = strtok(NULL, " "); // valid check next word 
    }
    
    // if every word was valid check 
    if (all_valid == 1) {
        printf("%d: %s\n", msgIndex, plaintext);
        (*valid_count)++;
    }
}

// recursivley checking n! keys 
void recursive_check(int n, int size, char *candidate, const char *letter_set, 
                      const char *ciphertext, int msgIndex, int *valid_count) {
    // basecase n tracks how many letters to scramble 
    if (n == 1) {
        test_key(candidate, letter_set, size, ciphertext, msgIndex, valid_count);
        return;
    }

    for (int i = 0; i < n; i++) {
        //keep last char in same place and generate possible combos for other chars
        recursive_check(n - 1, size, candidate, letter_set, ciphertext, msgIndex, valid_count);
        if (n % 2 == 1) {
            swap(&candidate[0], &candidate[n - 1]); // if n odd swap first and last char 
        } else {
            swap(&candidate[i], &candidate[n - 1]); //n even thens swap i with last char 
        }
    }
}

int main(int argc, char *argv[]) {
    // error check 
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <batchFile> <wordList>\n", argv[0]);
        return 1;
    }

    // load into memory 
    load_dictionary(argv[2]);
    
    FILE *batch_file = fopen(argv[1], "r");
    // error check 
    if (!batch_file) {
        fprintf(stderr, "Error: Cannot open batch file %s\n", argv[1]);
        return 1;
    }

    char batch[MAX_BATCH_MSGS][MAX_MSG_LEN + 1];
    int msg_count = 0;
    
    // Read all ciphertext messages
    while (fgets(batch[msg_count], MAX_MSG_LEN + 1, batch_file) && msg_count < MAX_BATCH_MSGS) {
        size_t len = strlen(batch[msg_count]);
        if (len > 0 && batch[msg_count][len - 1] == '\n') {
            batch[msg_count][len - 1] = '\0';
        }
        msg_count++;
    }
    fclose(batch_file);

    // starting clock 
    struct timespec start_time, end_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);

    // go through each message
    for (int i = 0; i < msg_count; i++) {
        char letter_set[MAX_LETTERS + 1] = {0};
        int set_size = 0;
        int msgIndex = i + 1; 
        
        // find unique chars
        build_letter_set(batch[i], letter_set, &set_size);
        
        // temp buffer 
        char candidate_key[MAX_LETTERS + 1];
        strcpy(candidate_key, letter_set);
        
        int valid_count = 0; // tracker
        
        // gen n! keys 
        recursive_check(set_size, set_size, candidate_key, letter_set, batch[i], msgIndex, &valid_count);
        // if no valid words 
        if (valid_count == 0) {
            printf("%d: NONE\n", msgIndex);
        }
    }
    // end clock timing 
    clock_gettime(CLOCK_MONOTONIC, &end_time);
    
    // calc the time
    double elapsed = (end_time.tv_sec - start_time.tv_sec) + 
                     (end_time.tv_nsec - start_time.tv_nsec) / 1e9;
                     
    fprintf(stderr, "TIME: %.3f\n", elapsed);

    // free memory 
    for (int i = 0; i < dict_size; i++) {
        free(dictionary[i]);
    }
    free(dictionary);

    return 0;
}