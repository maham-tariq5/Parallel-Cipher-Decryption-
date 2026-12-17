# Parallel Cipher Decryption with Open MPI

A C11 parallel brute-force decryption tool built with **Open MPI** for **CIS 3090 (Assignment 2)**. The project encrypts lowercase text messages using a random per-message letter-permutation substitution cipher and decrypts batches of ciphertexts by exhaustively searching all $n!$ permutations against a sorted dictionary, comparing a serial implementation against a dynamic manager-worker MPI version.

## Table of Contents
- [Overview](#overview)
- [Features](#features)
- [How It Works](#how-it-works)
- [Prerequisites](#prerequisites)
- [Compilation](#compilation)
- [Usage](#usage)
- [Project Structure](#project-structure)
- [Performance & Benchmarking](#performance--benchmarking)
- [Limitations & Bottlenecks](#limitations--bottlenecks)
- [Testing](#testing)

## Overview
The cipher maps up to 11 unique lowercase letters in a message (`MAX_LETTERS = 11`, max message length 255) to a random permutation of those same letters. Decryption tests every $n!$ permutation of a message's unique letter set using Heap's algorithm and validates candidate plaintexts against a dictionary using `bsearch`.

Because testing permutations for large unique letter sets is computationally expensive, `decryptParallel.c` distributes messages across multiple MPI processes using a dynamic manager-worker architecture.

## Features
- **Encryption Utility (`encrypt.c`):** Validates input format (lowercase letters and single spaces only, no leading/trailing/consecutive spaces, max 11 unique letters, max 255 characters) and generates a randomized permutation ciphertext.
- **Serial Baseline (`decryptSerial.c`):** Loads and sorts the wordlist (`qsort`), decrypts each message in a batch sequentially, validates words via `bsearch`, and reports total elapsed wall time using `clock_gettime(CLOCK_MONOTONIC)`.
- **Parallel MPI Decryptor (`decryptParallel.c`):**
  - Broadcasts the dictionary buffer from Rank 0 to all workers via `MPI_Bcast` so only one rank touches the filesystem.
  - Dynamically dispatches ciphertext messages on demand using `TAG_REQUEST`, `TAG_WORK`, `TAG_RESULT`, and `TAG_STOP`.
  - Tracks per-rank message counts, keys tested, and busy durations, gathering them with `MPI_Gather` and reducing overall runtime with `MPI_Reduce`.
- **Automated Benchmarking (`run.py`):** Runs 10 trials each for Serial and Parallel ($p = 2, 3, 4$), saves raw `stderr` logs to `raw_stderr_logs/`, exports individual timings to `experiment_all_runs.csv`, and prints a mean/median summary table.

## How It Works
1. **Dictionary Loading:** Rank `0` reads the wordlist file into a single buffer, broadcasts its size and contents to all ranks via `MPI_Bcast`, and every rank parses and sorts its own in-memory copy.
2. **Dynamic Work Queue:** Rank `0` reads up to `100` ciphertext messages (`MAX_BATCH_MSGS`) from the batch file and acts exclusively as a manager.
3. **Worker Requests:** Workers (`Rank 1..p-1`) send a `TAG_REQUEST` message carrying the count of valid plaintexts found in their previous job (followed by `TAG_RESULT` messages if any).
4. **Task Dispatch & Shutdown:** The manager receives requests from any worker (`MPI_ANY_SOURCE`), buffers results, and replies with either the next ciphertext (`TAG_WORK`) or a termination signal (`TAG_STOP`) when the queue is empty.
5. **Metrics & Output:** After all workers exit, Rank `0` prints per-rank stats (`RANK`, `MESSAGES`, `KEYS`, `BUSY`), global timings (`BUSY_MIN`, `BUSY_MAX`, `TIME`) to `stderr`, and the decrypted results to `stdout`.

## Prerequisites
- **GCC** with C11 support
- **Open MPI** (`mpicc` and `mpiexec`/`mpirun`)
- **Make**
- **Python 3** (optional, for running `run.py`)

## Compilation
Use the included `makefile` to build all three executables (`encrypt`, `decryptSerial`, and `decryptParallel`) with `-Wall -O2 -std=c11`:

```bash
make
