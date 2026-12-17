#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_MSG_LEN 255
#define MAX_LETTERS 11

// helper for all error checks on input 
int validate_format(const char *plaintext, int len) {
    // checking if nothing is entered
    if (len == 0) {
        fprintf(stderr, "Error: Message is empty.\n");
        return 1;
    }
    // checking if theres too many spaces
    if (plaintext[0] == ' ' || plaintext[len - 1] == ' ') {
        fprintf(stderr, "Error: Message contains leading or trailing spaces.\n");
        return 1;
    }

    for (int i = 0; i < len; i++) {
        char c = plaintext[i];
        
        // Checking for multiple consecutive spaces
        if (c == ' ') {
            if (i < len - 1 && plaintext[i + 1] == ' ') {
                fprintf(stderr, "Error: Message contains consecutive spaces.\n");
                return 1;
            }
        } 
        // making sure all inputs are lower case 
        else if (c < 'a' || c > 'z') {
            fprintf(stderr, "Error: Invalid character '%c'. Only lower-case letters and spaces are allowed.\n", c);
            return 1;
        }
    }
    return 0;
}

// building letter set, pulling all unique letters from plaintext 
int build_letter_set(const char *plaintext, char *letter_set, int *set_size) {
    int len = strlen(plaintext); // get number of chars in input
    *set_size = 0; // initalizing letter count 

    // loop through every char 
    for (int i = 0; i < len; i++) {
        if (plaintext[i] == ' ') continue; // skip spaces
        
        int found = 0; // tracking if char has already been seen
        // loop through unique letters collected and check if the char matches anything
        for (int j = 0; j < *set_size; j++) {
            if (letter_set[j] == plaintext[i]) {
                found = 1;
                break;
            }
        }
        // brand new letter if not found in set 
        if (!found) {
            if (*set_size < MAX_LETTERS) {
                letter_set[(*set_size)++] = plaintext[i]; // add new letter if 11 or less 
            } else {
                return 1; 
            }
        }
    }
    letter_set[*set_size] = '\0'; // null terminator
    return 0;
}

// Randomize the letter set to create the encryption key.
void build_key(const char *letter_set, int set_size, char *key) {
    // copying letter set 
    strcpy(key, letter_set);
    
    // looping backwards starting at last letter 
    for (int i = set_size - 1; i > 0; i--) {
        int j = rand() % (i + 1); // pick random index
        // swapping letters at i and j 
        char temp = key[i];
        key[i] = key[j];
        key[j] = temp;
    }
}

// Substitutes plaintext letters with key letters.
void encrypt_message(const char *plaintext, const char *letter_set, const char *key, int set_size, char *ciphertext) {
    int len = strlen(plaintext); // get number of chars 
    
    // loop through every char 
    for (int i = 0; i < len; i++) {
        if (plaintext[i] == ' ') {
            ciphertext[i] = ' ';
        } else {
            // search through letter set
            for (int j = 0; j < set_size; j++) {
                if (letter_set[j] == plaintext[i]) {
                    ciphertext[i] = key[j];
                    break;
                }
            }
        }
    }
    ciphertext[len] = '\0'; 
}


int main(int argc, char *argv[]) {
    // error check 
    if (argc != 2) {
        fprintf(stderr, "Usage: %s \"<plaintext>\"\n", argv[0]);
        return 1;
    }

    char *plaintext = argv[1]; // storing string and getting length
    int len = strlen(plaintext);

    // error check 
    if (len > MAX_MSG_LEN) {
        fprintf(stderr, "Error: Message length exceeds maximum of %d characters.\n", MAX_MSG_LEN);
        return 1;
    }

    // call helper to verify input 
    if (validate_format(plaintext, len) != 0) {
        return 1;
    }

    char letter_set[MAX_LETTERS + 1] = {0};
    int set_size = 0;
    
    // calling letter set function to build 
    if (build_letter_set(plaintext, letter_set, &set_size) != 0) {
        fprintf(stderr, "Error: Message contains more than %d distinct letters.\n", MAX_LETTERS);
        return 1;
    }

    // Build the key
    char key[MAX_LETTERS + 1] = {0};
    
    srand((unsigned int)time(NULL)); 
    
    build_key(letter_set, set_size, key);

    // Encrypt the plaintext and print to stdout
    char ciphertext[MAX_MSG_LEN + 1] = {0};
    encrypt_message(plaintext, letter_set, key, set_size, ciphertext);

    printf("%s\n", ciphertext);

    return 0;
}