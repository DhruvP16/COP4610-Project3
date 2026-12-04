# COP4610-Project 3 (group 43)
Project 3 focuses on implementing a FAT32 file system utility using C. The project involves reading and modifying a FAT32 file system image through a command-line interface. The utility allows users to mount an image, retrieve file system information, navigate directories, create files and directories, read and write files, move and rename entries, and delete files and directories. These operations involve managing the File Allocation Table (FAT), directory entries, data clusters, and open-file information.

## Table of Contents

1. [Group Members](#group-members)
2. [Division of Labor](#division-of-labor)
3. [File Listing](#file-listing)
4. [How to Compile & Execute](#how-to-compile--execute)
5. [Development Log](#development-log)
6. [Meetings](#meetings)
7. [Bugs](#bugs)
8. [Considerations](#considerations)
9. [Use of AI](#use-of-ai)

## Group Members
- **Rodney Carey**: rc24n@fsu.edu
  - Github ID: rodneycd
- **Dhruv Patel**: drp24@fsu.edu
  - Github ID: DhruvP16
- **Mahir Asef Bin Masud**: mm23bu@fsu.edu
  - Github ID: mm23bu


## Division of Labor

### Part 1: Mounting the Image

- Open the FAT32 image from the first command-line argument. If it cannot be opened, report the
  error and exit. Show the image name and current directory in the shell prompt.
- `info` reads the boot sector and reports the root cluster number, bytes per sector,
  sectors per cluster, data-region cluster count, entries in one FAT, and image size in bytes.
  Label each value and print it on its own line.
- `exit` closes the image and frees the shell's resources.
- **Assigned to**: Dhruv Patel, Rodney Carey

### Part 2: Navigation

- `cd DIRNAME` changes the current directory and updates the prompt. A missing name or a name
  that refers to a file produces an error and leaves the shell in the current directory.
- `ls` lists file and directory names in the current directory, including `.` and `..`.
- **Assigned to**: Dhruv Patel, Rodney Carey

### Part 3: Create

- `mkdir DIRNAME` creates a directory in the current directory.
- `creat FILENAME` creates a zero-byte file in the current directory.
- Both commands reject a name already used by either a file or a directory.
- **Assigned to**: Mahir Masud, Rodney Carey

### Part 4: Read

- `open FILENAME FLAGS` adds an existing file to the open-file table with offset zero. Accept
  `-r`, `-w`, `-rw`, or `-wr`. Report a missing file, a duplicate open, or an invalid mode.
- `close FILENAME` removes the file from the table. Report an error if it is missing or closed.
- `lsof` lists the index, name, mode, byte offset, and path of each open file. Report when the
  table is empty. The assignment assumes at most ten files are open at once.
- `lseek FILENAME OFFSET` sets an open file's byte offset. Reject a missing or closed file and
  any offset beyond the end of the file.
- `read FILENAME SIZE` reads up to `SIZE` bytes from the current offset, stops at end of file,
  and advances the offset by the number of bytes read. Require a file opened for reading.
- **Assigned to**: Mahir Masud, Rodney Carey

### Part 5: Update

- `write FILENAME "STRING"` writes the quoted text at the current offset of a file opened for
  writing. Extend the file as needed and advance the offset by the number of bytes written.
- `mv SOURCE DESTINATION` renames a file or directory, or moves it into an existing destination
  directory. Report an error if the source is missing, the source file is open, or the
  destination is an existing file.
- **Assigned to**: Dhruv Patel, Mahir Masud

### Part 6: Delete

- `rm FILENAME` removes a closed file's directory entry and frees its data clusters. Reject a
  missing name, a directory, or an open file.
- `rmdir DIRNAME` removes an empty directory's entry from its parent and frees its clusters.
  Exclude `.` and `..` from the emptiness check and protect both from removal. Reject a missing
  directory, a file, a nonempty directory, or a directory containing an open file.
- **Assigned to**: Dhruv Patel, Mahir Masud


## File Listing
```
proj3/
├── src/
│   ├── main.c
│   ├── lexer.c
│   ├── part1.c
│   ├── part2.c
│   ├── part3.c
│   ├── part4.c
│   ├── part5.c
│   └── part6.c
├── include/
│   ├── lexer.h
│   ├── part1.h
│   ├── part2.h
│   ├── part3.h
│   ├── part4.h
│   ├── part5.h
│   └── part6.h
├── obj/
├── bin/
├── fat32.img
├── Makefile
└── README.md
```
The `bin/` and `obj/` directories contain generated files and are excluded from the repository.

### File Descriptions

**Root Directory**
- `Makefile` – Provides build and cleanup commands for the project.
- `README.md` – Contains project information, instructions, contributions, and documentation.
- `fat32.img` – Contains the FAT32 file system image used to run and test the utility.

**Source Directory**
- `src/main.c` – Contains the main program loop, displays the shell prompt, processes user commands, and calls the appropriate functions.
- `src/lexer.c` – Handles parsing user input and separating commands and their arguments into tokens.
- `src/part1.c` – Handles mounting the FAT32 image, retrieving file system information, and closing the image.
- `src/part2.c` – Implements directory navigation and listing directory contents.
- `src/part3.c` – Implements file and directory creation.
- `src/part4.c` – Implements the open-file table and file opening, closing, seeking, and reading operations.
- `src/part5.c` – Implements writing data to files and moving or renaming files and directories.
- `src/part6.c` – Implements file and directory removal and releases allocated clusters.

**Include Directory**
- `include/lexer.h` – Contains declarations and definitions used for parsing user input.
- `include/part1.h` – Contains declarations and definitions for mounting the FAT32 image and retrieving file system information.
- `include/part2.h` – Contains declarations and definitions for directory navigation.
- `include/part3.h` – Contains declarations and definitions for creating files and directories.
- `include/part4.h` – Contains declarations and definitions for managing open files and reading file contents.
- `include/part5.h` – Contains declarations and definitions for writing, moving, and renaming files and directories.
- `include/part6.h` – Contains declarations and definitions for removing files and directories.

**Generated Directories**
- `bin/` – Contains the compiled `filesys` executable.
- `obj/` – Contains the compiled object files generated from the source files.


## How to Compile & Execute

### Requirements

- **Operating System:** Linux (Linprog)
- **Language:** C
- **Compiler:** GCC
- **Build Tools:** Make
- **Dependencies:** No external libraries required.
- **Additional Requirements:** A FAT32 file system image.

### Compilation

From the root directory of the project, run:

```bash
make
```

This compiles the source files into object files in the `obj/` directory and generates a single executable named `filesys` in the `bin/` directory.

### Execution

To run the program with the provided FAT32 image:

```bash
./bin/filesys fat32.img
```

The program opens the FAT32 image and displays a shell prompt similar to the following:

```
fat32.img/>
```

Commands can then be entered to interact with the file system.

Since the program directly modifies the provided FAT32 image, a copy of the original image can be created for testing:

```bash
cp fat32.img test.img
./bin/filesys test.img
```

This allows the program to be tested without modifying the original image.

### Cleanup

```bash
make clean
```

This removes the generated executable and object files.

## Development Log

Each member records their contributions here.

### Rodney Carey

| **Date** | **Work Completed / Notes** |
|----------|----------------------------|
| 2026-11-23 | Built and tested Part 2. Added `ls`, `cd`, and a prompt that shows the current path in the image. Tested nested directories and directories split across nonadjacent clusters. |
| 2026-11-24 | Moved the navigation helpers into Part 2, rebuilt the shell, and verified that a failed `cd` preserves the current directory. Committed the navigation changes. |
| 2026-11-24 | Documented the commands and error conditions for all six parts in the README. |
| 2026-12-03 | Built Part 4. Added `open`, `close`, `lsof`, `lseek`, and `read` with a ten-slot table that tracks each open file’s path, mode, and byte offset. |
| 2026-12-03 | Verified reads of `HELLO` and `LONGFILE` byte for byte. Tested fragmented files, invalid offsets, and end-of-file handling. Reran Parts 1–3 on copies of the image. |

### Dhruv Patel

| **Date** | **Work Completed / Notes** |
|----------|----------------------------|
| 2026-11-20 | Worked on Part 1, including opening the FAT32 image, reading the boot sector, implementing the `info` command, and testing the program. |
| 2026-12-03 | Worked on Part 5, implementing the `write` and `mv` commands, including updating file information and handling cluster allocation. |
| 2026-12-03 | Updated the lexer to handle quoted strings required by the `write` command. |
| 2026-12-04 | Worked on Part 6, implementing the `rm` and `rmdir` commands to remove directory entries and release allocated clusters. |

### Mahir Masud

| **Date** | **Work Completed / Notes** |
|----------|----------------------------|
| 2026-12-01 | Worked on Part 3, implementing FAT cluster allocation, updating FAT entries, and initializing new directory structures for the `mkdir` command  |
| 2026-12-02 | Implemented 8.3 filename formatting, directory entry insertion, and the `creat` command. |


## Meetings
We had three major meetings on Discord and all members attended.

### Meeting 1: November 18, 2026

We discussed the project requirements and the six parts that needed to be completed. We went over who would work on each part and how to divide the responsibilities among the group. We also discussed the initial file structure, how the different parts would be organized, and how we would use GitHub to manage our contributions.

### Meeting 2: November 28, 2026

We discussed the progress made on the project, including mounting the FAT32 image, navigating directories, creating files and directories, and managing open files. We also discussed how the different parts would interact with one another, including how directory entries, clusters, and the FAT would be accessed and modified. We went over issues encountered during implementation and discussed the remaining parts.

### Meeting 3: December 1, 2026

We discussed the implementation of the remaining parts, including writing to files, moving files and directories, and deleting files and directories. We also discussed integrating the different parts, testing commands individually and together, and checking error handling. Additionally, we reviewed the project documentation and the remaining tasks needed before submission.

## Bugs
No confirmed bugs have been documented at this time.

## Considerations
- The program assumes that the provided file system image is a valid FAT32 image.
- A maximum of 10 files can be open at the same time.
- Files must be opened with the appropriate access permissions before reading or writing.
- File offsets cannot exceed the current size of the file when using `lseek`.
- Files and directories cannot be created with names that already exist in the current directory.
- Open files cannot be moved or deleted.
- Only empty directories can be removed, and the special directory entries `.` and `..` cannot be deleted.
- All modifications are made directly to the provided FAT32 image.

## Use of AI
At the beginning of the project, ChatGPT was used to help us understand the different aspects and components of the FAT32 file system. The provided PowerPoint slides were uploaded to ChatGPT to explain concepts such as the boot sector, File Allocation Table (FAT), directory entries, data clusters, and how the different regions of the file system work together.

During the implementation of the different parts, ChatGPT was used to help understand and verify the math calculations like cluster locations, byte offsets, sector positions, and FAT entry locations.

Additionally, ChatGPT was used to help create test cases for the different parts of the project. The test cases were used to verify that the implemented commands worked as expected.

