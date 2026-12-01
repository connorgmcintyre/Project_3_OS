#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>

#define MAX_ENTRIES 128
#define MAX_NAME_LEN 64
#define MAX_PATH_LEN 512
#define MAX_FILE_SIZE 1024 // 1KB

#define SAVE_FILE "vfs.dat" //disc

// Entry types
#define TYPE_UNUSED 0
#define TYPE_FILE   1
#define TYPE_DIR    2

//Single file or directory
typedef struct {
    char name[MAX_NAME_LEN];
    char data[MAX_FILE_SIZE];
    int type;
    int id;
    int parent_id;
    int size;
} VFSEntry;

// Virtual file system state
VFSEntry vfs_table[MAX_ENTRIES];
int current_dir_id=0;

//checks the name
int find_entry_in_dir(int parent_id, const char *name) {
    for (int i=0; i<MAX_ENTRIES; i++) {
        if (i != 0 && vfs_table[i].type != TYPE_UNUSED &&
            vfs_table[i].parent_id == parent_id &&
            strcmp(name, vfs_table[i].name) == 0) {
            return i;
        }
    }
    return -1;
}

//sets up the root directory in slot 0 so it is never handed out
void init_vfs(void) {
    memset(vfs_table, 0, sizeof(vfs_table));
    vfs_table[0].id = 0;
    vfs_table[0].parent_id = 0;
    vfs_table[0].type = TYPE_DIR;
    strcpy(vfs_table[0].name, "/");
    vfs_table[0].size = 0;
    current_dir_id = 0;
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
        unsigned char c = (unsigned char)name[i];
        // '/' is the path separator, quotes are argument delimiters
        if (c == '/' || c == '"' || c == '\'' || !isprint(c)) {
            return false;
        }
    }
    return true;
}

void save_vfs(void){
    FILE *fp = fopen(SAVE_FILE, "wb");
    if (fp == NULL) {
        printf("uh oh we can't save \n");
        return;
    }
    fwrite (vfs_table, sizeof(VFSEntry), MAX_ENTRIES, fp);
    fclose(fp);
}

bool load_vfs(void) {
    FILE *fp = fopen(SAVE_FILE, "rb");
    if (fp == NULL) {
        return false; // first run, nothing saved yet
    }
    size_t count = fread(vfs_table, sizeof(VFSEntry), MAX_ENTRIES, fp);
    fclose(fp);

    // reject a truncated/old-format file or one without a valid root
    if (count != MAX_ENTRIES || vfs_table[0].type != TYPE_DIR) {
        return false;
    }
    current_dir_id = 0;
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

// Resolves a relative or absolute path ("a/b", "../x", "/dir/file") to an
// entry id. Every component except the last must be a directory.
// Returns -1 if any part of the path doesn't exist.
int resolve_path(const char *path) {
    char path_copy[MAX_PATH_LEN];
    strncpy(path_copy, path, MAX_PATH_LEN - 1);
    path_copy[MAX_PATH_LEN - 1] = '\0';

    int id = (path_copy[0] == '/') ? 0 : current_dir_id;
    char *token = strtok(path_copy, "/");

    while (token != NULL) {
        if (vfs_table[id].type != TYPE_DIR) {
            return -1; // tried to walk through a file
        }
        if (strcmp(token, "..") == 0) {
            if (id != 0) {
                id = vfs_table[id].parent_id;
            }
        } else if (strcmp(token, ".") != 0) {
            id = find_entry_in_dir(id, token);
            if (id == -1) {
                return -1;
            }
        }
        token = strtok(NULL, "/");
    }
    return id;
}

// Works out where a cp/mv destination points.
// - If it names an existing directory, the item goes inside it under src_name.
// - Otherwise the last component is the new name and everything before it
//   must be an existing directory.
// Fills parent_out/name_out and returns true on success.
bool resolve_destination(const char *destination, const char *src_name,
                         int *parent_out, char *name_out) {
    int dest_id = resolve_path(destination);
    if (dest_id != -1 && vfs_table[dest_id].type == TYPE_DIR) {
        *parent_out = dest_id;
        strcpy(name_out, src_name);
        return true;
    }

    const char *slash = strrchr(destination, '/');
    if (slash == NULL) {
        // plain name: goes in the current directory
        *parent_out = current_dir_id;
        strncpy(name_out, destination, MAX_NAME_LEN - 1);
        name_out[MAX_NAME_LEN - 1] = '\0';
        return is_valid_name(destination) && strlen(destination) < MAX_NAME_LEN;
    }

    // split "parent/path/name" into its parent path and final name
    char parent_path[MAX_PATH_LEN];
    size_t parent_len = (size_t)(slash - destination);
    if (parent_len >= MAX_PATH_LEN) {
        return false;
    }
    if (parent_len == 0) {
        strcpy(parent_path, "/"); // e.g. "/name"
    } else {
        memcpy(parent_path, destination, parent_len);
        parent_path[parent_len] = '\0';
    }

    const char *last = slash + 1;
    if (!is_valid_name(last)) {
        return false; // also catches a trailing '/' on a non-existent dir
    }

    int parent_id = resolve_path(parent_path);
    if (parent_id == -1 || vfs_table[parent_id].type != TYPE_DIR) {
        return false;
    }

    *parent_out = parent_id;
    strcpy(name_out, last);
    return true;
}

// builds the absolute path of a directory into out
void get_path(int dir_id, char *out, size_t out_size) {
    if (dir_id == 0) {
        snprintf(out, out_size, "/");
        return;
    }
    // walk up to root, then print the chain in reverse
    int chain[MAX_ENTRIES];
    int depth = 0;
    int id = dir_id;
    while (id != 0 && depth < MAX_ENTRIES) {
        chain[depth++] = id;
        id = vfs_table[id].parent_id;
    }

    out[0] = '\0';
    for (int i = depth - 1; i >= 0; i--) {
        strncat(out, "/", out_size - strlen(out) - 1);
        strncat(out, vfs_table[chain[i]].name, out_size - strlen(out) - 1);
    }
}

void cmd_pwd(void) {
    char out[MAX_PATH_LEN];
    get_path(current_dir_id, out, sizeof(out));
    printf("%s\n", out);
}

void cmd_write(const char *name, const char *data){
    int i = find_entry_in_dir(current_dir_id, name);
    if (i == -1) {
        printf("Error: File '%s' not found.\n", name);
        return;
    } else if (vfs_table[i].type != TYPE_FILE){
        printf("Error: '%s' is not a file.\n", name);
        return;
    }
    if (strlen(data) >= MAX_FILE_SIZE) {
        printf("Error: Data exceeds maximum file size.\n");
        return;
    }
    memcpy(vfs_table[i].data, data, strlen(data) + 1);
    vfs_table[i].size = strlen(vfs_table[i].data);
    return;
}

void cmd_read(const char *name){
    int i = find_entry_in_dir(current_dir_id, name);
    if (i == -1) {
        printf("Error: File '%s' not found.\n", name);
        return;
    } else if (vfs_table[i].type != TYPE_FILE){
        printf("Error: '%s' is not a file.\n", name);
        return;
    }
    printf("%s\n", vfs_table[i].data);
    return;
}

void cmd_cp(const char *source, const char *destination){
    int src_id = resolve_path(source);
    if (src_id == -1) {
        printf("Error: Source '%s' not found.\n", source);
        return;
    } else if (vfs_table[src_id].type != TYPE_FILE){
        printf("Error: '%s' is not a file.\n", source);
        return;
    }

    int dest_parent;
    char dest_name[MAX_NAME_LEN];
    if (!resolve_destination(destination, vfs_table[src_id].name,
                             &dest_parent, dest_name)) {
        printf("Error: Invalid destination '%s'.\n", destination);
        return;
    }
    if (find_entry_in_dir(dest_parent, dest_name) != -1) {
        printf("Error: Destination '%s' already exists.\n", dest_name);
        return;
    }

    int free_id = find_free_entry();
    if (free_id == -1) {
        printf("Error: Disk Full\n");
        return;
    }

    vfs_table[free_id] = vfs_table[src_id];
    vfs_table[free_id].id = free_id;
    vfs_table[free_id].parent_id = dest_parent;
    strcpy(vfs_table[free_id].name, dest_name);

    printf("File copied successfully.\n");
}

void cmd_mv(const char *source, const char *destination){
    int src_id = resolve_path(source);
    if (src_id == -1) {
        printf("Error: Source '%s' not found.\n", source);
        return;
    }
    if (src_id == 0) {
        printf("Error: Cannot move the root directory.\n");
        return;
    }

    int dest_parent;
    char dest_name[MAX_NAME_LEN];
    if (!resolve_destination(destination, vfs_table[src_id].name,
                             &dest_parent, dest_name)) {
        printf("Error: Invalid destination '%s'.\n", destination);
        return;
    }

    // a directory can't be moved into itself or anything underneath it
    for (int id = dest_parent; ; id = vfs_table[id].parent_id) {
        if (id == src_id) {
            printf("Error: Cannot move a directory into itself.\n");
            return;
        }
        if (id == 0) break;
    }

    if (find_entry_in_dir(dest_parent, dest_name) != -1) {
        printf("Error: Destination '%s' already exists.\n", dest_name);
        return;
    }

    vfs_table[src_id].parent_id = dest_parent;
    strcpy(vfs_table[src_id].name, dest_name);

    printf("Moved successfully.\n");
}

void cmd_rm(const char *name){
    int id = find_entry_in_dir(current_dir_id, name);
    if(id == -1) {
        printf("Error: File '%s' not found.\n", name);
        return;
    }

    if (vfs_table[id].type == TYPE_DIR) {
        // a directory can only be removed if nothing lists it as a parent
        for (int i = 1; i < MAX_ENTRIES; i++) {
            if (vfs_table[i].type != TYPE_UNUSED && vfs_table[i].parent_id == id) {
                printf("Error: Directory '%s' is not empty.\n", name);
                return;
            }
        }
    }

    // wipe the slot so a reused entry doesn't inherit old data
    memset(&vfs_table[id], 0, sizeof(VFSEntry));
    printf("'%s' removed successfully.\n", name);
}

#define MAX_ARGS 16

// Splits line into arguments in place. Text inside "double" or 'single'
// quotes is kept together (spaces included) and the quotes are removed.
// Returns the argument count, or -1 on an unterminated quote / too many args.
int parse_args(char *line, char *argv[], int max_args) {
    int argc = 0;
    char *src = line;
    char *dst = line;

    while (*src) {
        while (*src == ' ' || *src == '\t') src++;
        if (*src == '\0') break;
        if (argc >= max_args) return -1;

        argv[argc++] = dst;
        while (*src && *src != ' ' && *src != '\t') {
            if (*src == '"' || *src == '\'') {
                char quote = *src++;
                while (*src && *src != quote) {
                    *dst++ = *src++;
                }
                if (*src != quote) return -1; // unterminated
                src++; // skip closing quote
            } else {
                *dst++ = *src++;
            }
        }
        if (*src) src++; // step past the separator
        *dst++ = '\0';
    }
    return argc;
}

int main(void) {
    if (!load_vfs()){
        init_vfs();
    }
    int exit = 0;
    while (!exit){
        char command[256];
        char prompt_path[MAX_PATH_LEN];
        get_path(current_dir_id, prompt_path, sizeof(prompt_path));
        printf("vfs:%s> ", prompt_path);
        if (fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }

        // No newline means the line didn't fit in the buffer: throw away the
        // rest of it so it doesn't get run as a second command
        if (strchr(command, '\n') == NULL && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
            printf("Error: Command too long (max %zu characters).\n",
                   sizeof(command) - 2);
            continue;
        }

        // Remove trailing newline
        command[strcspn(command, "\n")] = 0;

        char *argv[MAX_ARGS];
        int argc = parse_args(command, argv, MAX_ARGS);
        if (argc < 0) {
            printf("Error: Unterminated quote or too many arguments.\n");
            continue;
        }
        if (argc == 0) {
            continue;
        }

        char *cmd = argv[0];
        char *arg = (argc > 1) ? argv[1] : NULL;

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
                cmd_cd("/"); //if you know, you know
            }
        } else if (strcmp(cmd, "exit") == 0) {
            exit = 1;
            printf("Saving... \n");
        } else if (strcmp(cmd, "pwd") == 0) {
            cmd_pwd();
        } else if (strcmp(cmd, "write") == 0) {
            if (argc < 3) {
                printf("Error: 'write' requires a name and data argument.\n");
            } else {
                // join any unquoted words back into a single data string
                char data[MAX_FILE_SIZE + 1] = "";
                for (int i = 2; i < argc; i++) {
                    if (i > 2) strncat(data, " ", sizeof(data) - strlen(data) - 1);
                    strncat(data, argv[i], sizeof(data) - strlen(data) - 1);
                }
                cmd_write(arg, data);
            }
        } else if (strcmp(cmd, "read") == 0) {
            if (arg != NULL) {
                cmd_read(arg);
            } else {
                printf("Error: 'read' requires a name argument.\n");
            }
        } else if (strcmp(cmd, "cp") == 0) {
            if (argc != 3) {
                printf("Error: 'cp' requires a source and destination argument.\n");        
            } else {
                cmd_cp(arg, argv[2]);
            }
        } else if (strcmp(cmd, "clear") == 0) {
            init_vfs();
            printf("Disc cleared. \n");
        } else if (strcmp(cmd, "mv") == 0) {
            if (argc != 3) {
                printf("Error: 'mv' requires a source and destination argument.\n");
            } else {
                cmd_mv(arg, argv[2]);
            } 
        } else if (strcmp(cmd, "rm") == 0){
            if (arg != NULL) {
                cmd_rm(arg);
            } else {
                printf("Error: 'rm' requires a name argument.\n");
            }
        } else {
            printf("Error: Unknown command '%s'.\n", cmd);
        }
    }
    save_vfs();
    return 0;
}
