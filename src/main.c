#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>

#define MAX_ENTRIES 128
#define MAX_NAME_LEN 64
#define MAX_PATH_LEN 512

// Entry types
#define TYPE_UNUSED 0
#define TYPE_FILE   1
#define TYPE_DIR    2

//Single file or directory
typedef struct {
    char name[MAX_NAME_LEN];
    int type;
    int id;
    int parent_id;
    int size;
}VFSEntry;

// Virtual file system state
VFSEntry vfs_table[MAX_ENTRIES];
int current_dir_id=0;

//checks the name
int find_entry_in_dir(int parent_id, const char *name) {
    for (int i=0; i<MAX_ENTRIES; i++) {
        if (vfs_table[i].parent_id == parent_id && strcmp(name, vfs_table[i].name) == 0 && vfs_table[i].type != TYPE_UNUSED) {
            return i;
        }
    }
    return -1;
}

//finds the first unused slot in the vfs table
int find_free_entry(void) {
    for (int i=0; i<MAX_ENTRIES; i++) {
        if (vfs_table[i].type == TYPE_UNUSED) {
            return i;
        }
    }
    return -1; //disk full
}

//Validates the file name
bool is_valid_name(const char *name) {
    if (name == NULL || strlen(name) == 0|| strlen(name) >= MAX_NAME_LEN) {
        return false;
    }
    if ((strcmp(name, ".") == 0) || (strcmp(name, "..") == 0)) {
        return false;
    }
    for (int i=0; name[i] != '\0'; i++) {
        if (name[i] == '.') {
            return false;
        }
    }
    return true;
}

// 1. Create a directory in the current working directory
void cmd_mkdir(const char *name) {
    if (!is_valid_name(name)) {
        printf("Error: Invalid name\n");
        return;
    }
    if (find_entry_in_dir(current_dir_id, name) != -1) {
        printf("Error: Name already exists\n");
        return;
    }
    int free_id = find_free_entry();
    if (free_id == -1) {
        printf("Error: Disk Full\n");
        return;
    }

    vfs_table[free_id].id = free_id;
    vfs_table[free_id].parent_id = current_dir_id;
    vfs_table[free_id].type = TYPE_DIR;
    strcpy(vfs_table[free_id].name, name);
    vfs_table[free_id].size = 0;

    printf("Directory created successfully.\n");
}

// 2. Create an empty file in the current working directory
void cmd_touch(const char *name) {
    if (!is_valid_name(name)) {
        printf("Error: Invalid name\n");
        return;
    }
    if (find_entry_in_dir(current_dir_id, name) != -1) {
        printf("Error: Name already exists\n");
        return;
    }
    int free_id = find_free_entry();
    if (free_id == -1) {
        printf("Error: Disk Full\n");
        return;
    }

    vfs_table[free_id].id = free_id;
    vfs_table[free_id].parent_id = current_dir_id;
    vfs_table[free_id].type = TYPE_FILE;
    strcpy(vfs_table[free_id].name, name);
    vfs_table[free_id].size = 0;

    printf("File created successfully.\n");
}

// 3. List all files and directories inside the current working directory
void cmd_ls(void) {
    for (int i = 0; i < MAX_ENTRIES; i++) {
        if (i != 0 &&
            vfs_table[i].type != TYPE_UNUSED &&
            vfs_table[i].parent_id == current_dir_id) {

            if (vfs_table[i].type == TYPE_DIR) {
                printf("%s/\n", vfs_table[i].name);
            } else if (vfs_table[i].type == TYPE_FILE) {
                printf("%s (%d bytes)\n", vfs_table[i].name, vfs_table[i].size);
            }
            }
    }
}

// 4. Navigate directories (supports "/", "..", relative paths, and absolute paths)
void cmd_cd(const char *path) {
    if (strcmp(path, "/") == 0) {
        current_dir_id = 0;
        return;
    }

    if (strcmp(path, "..") == 0) {
        if (current_dir_id != 0) {
            current_dir_id = vfs_table[current_dir_id].parent_id;
        }
        return;
    }

    char path_copy[MAX_PATH_LEN];
    strncpy(path_copy, path, MAX_PATH_LEN - 1);
    path_copy[MAX_PATH_LEN - 1] = '\0';

    int target_dir = (path_copy[0] == '/') ? 0 : current_dir_id;
    char *token = strtok(path_copy, "/");

    while (token != NULL) {
        if (strcmp(token, "..") == 0) {
            if (target_dir != 0) {
                target_dir = vfs_table[target_dir].parent_id;
            }
        } else if (strcmp(token, ".") != 0) {
            int found_id = find_entry_in_dir(target_dir, token);
            if (found_id == -1) {
                printf("Error: Directory '%s' not found.\n", token);
                return;
            }
            if (vfs_table[found_id].type != TYPE_DIR) {
                printf("Error: '%s' is not a directory.\n", token);
                return;
            }
            target_dir = found_id;
        }
        token = strtok(NULL, "/");
    }

    current_dir_id = target_dir;
}

int main(void) {
    int exit = 0;
    while (!exit){
        char command[256];
        printf("vfs> ");
        if (fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }

        // Remove trailing newline
        command[strcspn(command, "\n")] = 0;

        char *cmd = strtok(command, " ");
        char *arg = strtok(NULL, " ");

        if (cmd == NULL) {
            continue;
        }

        if (strcmp(cmd, "mkdir") == 0) {
            if (arg != NULL) {
                cmd_mkdir(arg);
            } else {
                printf("Error: 'mkdir' requires a name argument.\n");
            }
        } else if (strcmp(cmd, "touch") == 0) {
            if (arg != NULL) {
                cmd_touch(arg);
            } else {
                printf("Error: 'touch' requires a name argument.\n");
            }
        } else if (strcmp(cmd, "ls") == 0) {
            cmd_ls();
        } else if (strcmp(cmd, "cd") == 0) {
            if (arg != NULL) {
                cmd_cd(arg);
            } else {
                printf("Error: 'cd' requires a path argument.\n");
            }
        } else if (strcmp(cmd, "exit") == 0) {
            exit = 1;
        } else {
            printf("Error: Unknown command '%s'.\n", cmd);
        }
    }
    return 0;
}
