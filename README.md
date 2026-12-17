# Parallel Cipher Decryption with Open MPI

A high-performance parallel decryption tool implemented in **[C / C++]** using **Open MPI** (Message Passing Interface). This project distributes the decryption workload across multiple processes to accelerate **[brute-force key search / large-file decryption / dictionary attack]** for **[Cipher Name, e.g., Caesar / Vigenère / XOR / AES]**.

## Table of Contents
- [Overview](#overview)
- [Features](#features)
- [How It Works](#how-it-works)
- [Prerequisites](#prerequisites)
- [Compilation](#compilation)
- [Usage](#usage)
- [Project Structure](#project-structure)
- [Performance & Benchmarking](#performance--benchmarking)
- [License](#license)

## Overview
Decrypting large ciphertexts or searching through massive keyspaces sequentially can be time-consuming. By leveraging Open MPI, this project splits the **[keyspace / ciphertext]** evenly across available CPU cores (or cluster nodes), reducing execution time significantly as the number of processes scales.

## Features
- **Distributed Workload:** Uses MPI to partition the **[keyspace / input file]** across `N` worker processes.
- **Early Termination (Optional):** *[Keep if applicable]* Stops all worker processes as soon as the correct key/plaintext is found.
- **Built-in Timing:** Uses `MPI_Wtime()` to measure execution time and speedup across different process counts.
- **Configurable Input:** Supports command-line arguments for ciphertext files, key ranges, or output paths.

## How It Works
1. **Initialization:** Rank `0` (the master process) reads the input ciphertext and broadcasts necessary metadata (such as ciphertext length or key range) to all processes using `MPI_Bcast`.
2. **Work Distribution:** The **[keyspace / ciphertext data]** is divided among all MPI ranks using **[domain decomposition / `MPI_Scatter` / chunk indexing based on rank and size]**.
3. **Parallel Decryption:** Each process independently decrypts its assigned chunk (or tests its assigned subset of keys) and evaluates the output *[e.g., against a dictionary or frequency analysis metric]*.
4. **Result Aggregation:** Results are sent back to rank `0` using **[`MPI_Gather` / `MPI_Reduce` / `MPI_Send` & `MPI_Recv`]**, which writes or prints the final decrypted plaintext and execution time.

## Prerequisites
- **Open MPI** (`libopenmpi-dev`, `openmpi-bin` on Ubuntu/Debian, or `open-mpi` via Homebrew on macOS)
- **GCC / G++** (or compatible C/C++ compiler)
- **Make** *(optional, if using a Makefile)*

### Installing Open MPI
**Ubuntu / Debian:**
```bash
sudo apt update && sudo apt install -y openmpi-bin libopenmpi-dev
