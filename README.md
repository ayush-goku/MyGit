# Mini Version Control System

This project is a mini version control system (VCS) that replicates core Git functionalities. It is implemented in C++ within the `mygit.cpp` file and supports commands such as initializing a repository, hashing objects, adding files, committing changes, and viewing the log history. This README provides an overview of the commands, setup instructions, and usage examples.

## Features

### 1. Initialize Repository
**Command**: `./mygit init`  
Initializes a new repository by creating a hidden `.mygit` directory to store version control data.

### 2. Hash-Object
**Command**: `./mygit hash-object [-w] <filename>`  
Calculates the SHA-1 hash of a file. If the `-w` option is used, it stores the file as a blob object in the repository.

### 3. Cat-File
**Command**: `./mygit cat-file <flag> <file_sha>`  
Displays content (`-p`), size (`-s`), or type (`-t`) of a file stored in the repository by SHA-1 hash.

### 4. Write Tree
**Command**: `./mygit write-tree`  
Creates and stores a tree object representing the current directory structure.

### 5. List Tree
**Command**: `./mygit ls-tree [--name-only] <tree_sha>`  
Lists files and directories in a tree object with details or only names if `--name-only` is used.

### 6. Add Files
**Command**: `./mygit add <files...>` or `./mygit add .`  
Stages specific files or all files in the current directory for the next commit.

### 7. Commit Changes
**Command**: `./mygit commit -m "Commit message"`  
Creates a commit object representing the current state of the repository, with optional commit message.

### 8. Log Command
**Command**: `./mygit log`  
Displays the commit history in reverse chronological order.

### 9. Checkout Command
**Command**: `./mygit checkout <commit_sha>`  
Switches the working directory to the state recorded in a specific commit.

## Assumptions and Implementation Details

- **SHA-1 Hashing**: Used to create unique identifiers for files and commit objects.
- **Compression**: Implemented to optimize storage for blob and tree objects.
- **Error Handling**: Included to manage invalid commands, missing files, and invalid SHA references.
- **File System Structure**: The `.mygit` directory stores objects and metadata to track staged and committed changes.

## Setup and Compilation

### Requirements
- C++11 or later.

### Compilation
Run the following command to compile:
```bash
g++ mygit.cpp -o mygit -lssl -lcrypto