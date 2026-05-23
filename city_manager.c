// gcc -Wall city_manager.c -o city_manager
// gcc -Wall monitor_reports.c -o monitor_reports
// gcc -Wall city_hub.c -o city_hub
// gcc -Wall scorer.c -o scorer
// city_manager --role manager --user alice --add
// city_manager --role inspector --user bob --add
// city_manager --role manager --user alice --list

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>

#include "city_manager.h"

// ----------------------
// ----- AI Filter ------
// ----------------------

int parse_condition(const char *input, char *field, char *op, char *value) {
    // Array of supported operators. Order matters! 
    // Check two-character operators (>=, <=, ==) before single-character (>, <)
    const char *operators[] = {"==", ">=", "<=", ">", "<"};
    int num_ops = 5;

    for (int i = 0; i < num_ops; i++) {
        // strstr finds the first occurrence of the operator in the input string
        char *pos = strstr(input, operators[i]);
        if (pos != NULL) {
            // 1. Extract the field (everything before the operator)
            int field_len = pos - input;
            strncpy(field, input, field_len);
            field[field_len] = '\0'; // Null-terminate

            // 2. Extract the operator
            strcpy(op, operators[i]);

            // 3. Extract the value (everything after the operator)
            strcpy(value, pos + strlen(operators[i]));

            return 1; // Parse successful
        }
    }
    
    return 0; // Failed to find a valid operator
}

int match_condition(Report *r, const char *field, const char *op, const char *value) {
    // String matching for Category
    if (strcmp(field, "category") == 0) {
        if (strcmp(op, "==") == 0) return strcmp(r->category, value) == 0;
        return 0; // Categories only support exact matches (==)
    }
    // Numeric matching for Severity
    else if (strcmp(field, "severity") == 0) {
        int val = atoi(value);
        if (strcmp(op, "==") == 0) return r->severity == val;
        if (strcmp(op, ">=") == 0) return r->severity >= val;
        if (strcmp(op, "<=") == 0) return r->severity <= val;
        if (strcmp(op, ">")  == 0) return r->severity > val;
        if (strcmp(op, "<")  == 0) return r->severity < val;
    }
    // Numeric matching for ID
    else if (strcmp(field, "id") == 0) {
        int val = atoi(value);
        if (strcmp(op, "==") == 0) return r->id == val;
        if (strcmp(op, ">=") == 0) return r->id >= val;
        if (strcmp(op, "<=") == 0) return r->id <= val;
        if (strcmp(op, ">")  == 0) return r->id > val;
        if (strcmp(op, "<")  == 0) return r->id < val;
    }
    
    return 0; // Unknown field or unsupported operator
}

void filter_reports(const char *district, const char *role, const char *condition) {
    char path[512];
    snprintf(path, sizeof(path), "%s/reports.dat", district);

    // 1. Check read permissions
    check_permissions(path, role, 1, 0, 0);

    // 2. Parse the condition argument
    char field[32], op[4], value[64];
    if (!parse_condition(condition, field, op, value)) {
        fprintf(stderr, "Error: Invalid filter condition format '%s'.\n", condition);
        fprintf(stderr, "Use format: field operator value (e.g., severity>=2)\n");
        return;
    }

    // 3. Open the binary file
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error opening reports.dat");
        return;
    }

    Report r;
    int total_count = 0;
    int match_count = 0;

    printf("\n--- FILTER RESULTS FOR: %s %s %s ---\n", field, op, value);

    // 4. Iterate through reports and match
    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        total_count++;
        
        if (match_condition(&r, field, op, value)) {
            char rep_time[64];
            struct tm *rep_tm = localtime(&r.timestamp);
            strftime(rep_time, sizeof(rep_time), "%Y-%m-%d %H:%M:%S", rep_tm);

            printf("ID: %d | Inspector: %s\n", r.id, r.inspector);
            printf("Category: %s | Severity: %d\n", r.category, r.severity);
            printf("Location: X: %.2f, Y: %.2f\n", r.latitude, r.longitude);
            printf("Time: %s\n", rep_time);
            printf("Description: %s\n", r.description);
            printf("--------------------------------------------------\n");
            
            match_count++;
        }
    }

    close(fd);

    printf("Matched %d out of %d reports in district '%s'.\n", match_count, total_count, district);
}

// ----------------------
// ----- Functions ------
// ----------------------

void clear_input_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void mode_to_string(mode_t mode, char *str) {
    strcpy(str, "---------");

    if (mode & S_IRUSR) str[0] = 'r';
    if (mode & S_IWUSR) str[1] = 'w';
    if (mode & S_IXUSR) str[2] = 'x';
    
    if (mode & S_IRGRP) str[3] = 'r';
    if (mode & S_IWGRP) str[4] = 'w';
    if (mode & S_IXGRP) str[5] = 'x';
    
    if (mode & S_IROTH) str[6] = 'r';
    if (mode & S_IWOTH) str[7] = 'w';
    if (mode & S_IXOTH) str[8] = 'x';
}

void notify_monitor(const char *district, int report_id) {
    // 1. Determine the log file path for this specific report
    char log_path[512];
    snprintf(log_path, sizeof(log_path), "%s/logged_district", district);

    // Open the report's log file in append mode
    FILE *log_file = fopen(log_path, "a");
    if (log_file == NULL) {
        perror("Error opening report log file for monitor notification");
        return;
    }

    // 2. Attempt to read the monitor's PID
    FILE *pid_file = fopen(".monitor_pid", "r");
    if (pid_file == NULL) {
        fprintf(log_file, "Monitor Notification: FAILED (Monitor PID file not found. Monitor could not be informed.)\n");
        fclose(log_file);
        return;
    }

    pid_t monitor_pid;
    if (fscanf(pid_file, "%d", &monitor_pid) != 1) {
        // File exists but is empty or corrupted
        fprintf(log_file, "Monitor Notification: FAILED (Invalid or missing PID in .monitor_pid. Monitor could not be informed.)\n");
        fclose(pid_file);
        fclose(log_file);
        return;
    }
    fclose(pid_file);

    // 3. Send the SIGUSR1 signal to the monitor process
    if (kill(monitor_pid, SIGUSR1) == 0) {
        fprintf(log_file, "Monitor Notification: SUCCESS (Notified monitor process PID %d).\n", monitor_pid);
    } else {
        fprintf(log_file, "Monitor Notification: FAILED (Signal rejected or process %d dead. Monitor could not be informed.)\n", monitor_pid);
    }

    fclose(log_file);
}

void update_threshold(const char *district, const char *role, const char *user, const char *value) {
    // 1. Manager Role Check
    if (strcmp(role, "manager") != 0) {
        fprintf(stderr, "Error: Only managers can update the threshold.\n");
        return;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/district.cfg", district);

    // 2. Permission Check
    struct stat file_stat;
    if (stat(path, &file_stat) == -1) {
        perror("Error: stat() failed on district.cfg");
        return;
    }

    // Mask with 0777 to isolate only the 9 permission bits (rwxrwxrwx)
    mode_t current_perms = file_stat.st_mode & 0777;
    
    // If someone has changed them, refuse and print a diagnostic
    if (current_perms != 0640) {
        fprintf(stderr, "Diagnostic: Permissions for district.cfg have been altered (current: %03o, expected: 640). Refusing update.\n", current_perms);
        return;
    }

    // 3. Write the new threshold value
    // Using O_TRUNC to wipe the old value and replace it
    int fd = open(path, O_WRONLY | O_TRUNC);
    if (fd == -1) {
        perror("Error opening district.cfg for writing");
        return;
    }

    char buffer[64];
    int len = snprintf(buffer, sizeof(buffer), "severity_threshold=%s\n", value);
    if (write(fd, buffer, len) != len) {
        perror("Error writing to district.cfg");
    } else {
        printf("Threshold successfully updated to %s for district '%s'.\n", value, district);
    }
    
    close(fd);

    // 4. Log the action
    log_action(district, role, user, "update_threshold");
}

void remove_district(const char *district, const char *role, const char *user) {
    // 1. Manager Role Check
    if (strcmp(role, "manager") != 0) {
        printf("Error: Only managers can remove districts.\n");
        return;
    }

    // 2. Unlink Symbolic Link
    char sympath[512];
    snprintf(sympath, sizeof(sympath), "active_reports-%s", district);
    unlink(sympath);

    // 3. Create Child Process
    pid_t pid = fork();
    
    if(pid < 0) {
        printf("Error: Failed to create child process.\n");
        return;
    }
    if(pid == 0) {
        // 4. Delete District
        execlp("rm", "rm", "-rf", district, NULL);
        printf("Error: execlp() failed.\n");
        exit(1);
    }

    // 5. Confirm child process exited normally
    int status;  
    waitpid(pid, &status, 0); 
        
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        printf("District '%s' and all its contents were successfully deleted.\n", district);
    } 
    else {
        printf("Error: Failed to completely delete district '%s'.\n", district);
    }
}

void remove_record(const char *district, const char *role, const char *user, int report_id) {
    // 1. Manager Role Check
    if (strcmp(role, "manager") != 0) {
        fprintf(stderr, "Error: Only managers can remove reports.\n");
        return;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/reports.dat", district);

    // Check read/write permissions
    check_permissions(path, role, 1, 1, 0);

    // 2. Open file in Read/Write mode
    int fd = open(path, O_RDWR);
    if (fd == -1) {
        perror("Error opening reports.dat");
        return;
    }

    // 3. Get file size before removal
    struct stat file_stat;
    if (fstat(fd, &file_stat) == -1) {
        perror("Error getting file size");
        close(fd);
        return;
    }

    off_t original_size = file_stat.st_size;
    printf("File size before removal: %lld bytes\n", (long long)original_size);

    Report r;
    off_t target_offset = -1;

    // 4. Find the exact record position by its ID
    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        if (r.id == report_id) {
            // Found it! Calculate the starting byte of this record
            target_offset = lseek(fd, 0, SEEK_CUR) - sizeof(Report);
            break;
        }
    }

    if (target_offset == -1) {
        printf("Error: Report ID %d not found.\n", report_id);
        close(fd);
        return;
    }

    // 5. Shift subsequent records one position earlier
    off_t read_offset = target_offset + sizeof(Report);
    off_t write_offset = target_offset;

    while (read_offset < original_size) {
        // Move to the next record and read it
        lseek(fd, read_offset, SEEK_SET);
        if (read(fd, &r, sizeof(Report)) != sizeof(Report)) break;

        r.id -= 1;
        // Move back to the empty slot and write it
        lseek(fd, write_offset, SEEK_SET);
        if (write(fd, &r, sizeof(Report)) != sizeof(Report)) {
            perror("Error shifting record");
            close(fd);
            return;
        }

        read_offset += sizeof(Report);
        write_offset += sizeof(Report);
    }

    // 6. Truncate the file to chop off the duplicated last record
    off_t new_size = original_size - sizeof(Report);
    if (ftruncate(fd, new_size) == -1) {
        perror("Error truncating file");
    }
    
    close(fd);

    // Verify file size after removal 
    if (stat(path, &file_stat) == 0) {
        printf("File size after removal: %lld bytes\n", (long long)file_stat.st_size);
    }
    printf("Report %d removed successfully.\n", report_id);

    // 7. Log the action
    log_action(district, role, user, "remove_report");
}

void view_report(const char *district, const char *role, int report_id) {
    char path[512];
    snprintf(path, sizeof(path), "%s/reports.dat", district);

    // 1. Check read permissions. Both roles may view reports
    check_permissions(path, role, 1, 0, 0);

    // 2. Open the binary file for reading
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error opening reports.dat");
        return;
    }

    // 3. Jump straight to the specific record using lseek()
    off_t offset = (off_t)report_id * sizeof(Report);
    if (lseek(fd, offset, SEEK_SET) == -1) {
        perror("Error seeking to record position");
        close(fd);
        return;
    }

    Report r;
    // 4. Read exactly one record block
    ssize_t bytes_read = read(fd, &r, sizeof(Report));
    
    if (bytes_read == sizeof(Report)) {
        // Double-check the ID matches (helps detect if file was corrupted or shifted incorrectly)
        if (r.id != report_id) {
            printf("Warning: Found record at offset, but ID (%d) does not match requested ID (%d).\n", r.id, report_id);
        }

        // Format the timestamp
        char rep_time[64];
        struct tm *rep_tm = localtime(&r.timestamp);
        strftime(rep_time, sizeof(rep_time), "%Y-%m-%d %H:%M:%S", rep_tm);

        // Print the full details
        printf("\n--- REPORT %d DETAILS ---\n", report_id);
        printf("Inspector: %s\n", r.inspector);
        printf("Category: %s | Severity: %d\n", r.category, r.severity);
        printf("Location: X: %.2f, Y: %.2f\n", r.latitude, r.longitude);
        printf("Time: %s\n", rep_time);
        printf("Description: %s\n", r.description);
        printf("-------------------------\n\n");
    } else if (bytes_read == 0) {
        printf("Error: Report ID %d is out of bounds (End of file reached).\n", report_id);
    } else {
        printf("Error: Failed to read complete record for ID %d. File may be corrupted.\n", report_id);
    }

    close(fd);
}

void list_reports(const char *district, const char *role) {
    char path[512];
    snprintf(path, sizeof(path), "%s/reports.dat", district);

    // 1. Check read permissions. Both roles may read reports.dat
    check_permissions(path, role, 1, 0, 0);

    // 2. Get file stats to print the required header
    struct stat file_stat;
    if (stat(path, &file_stat) == -1) {
        perror("Error stating reports.dat");
        return;
    }

    char perms[10];
    mode_to_string(file_stat.st_mode, perms);

    // Format the modification timestamp
    char time_str[64];
    struct tm *tm_info = localtime(&file_stat.st_mtime);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

    // The list command must print the current permission bits, file size, and last modification time
    printf("\n--- FILE INFO ---\n");
    printf("Permissions : %s\n", perms);
    printf("Size        : %lld bytes\n", (long long)file_stat.st_size);
    printf("Modified    : %s\n", time_str);
    printf("-----------------\n\n");

    // 3. Open the binary file to read reports
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error opening reports.dat");
        return;
    }

    Report r;
    int count = 0;
    
    // Read the file sequentially, chunk by chunk, checking if exactly sizeof(Report) was read
    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        // Format the report's timestamp
        char rep_time[64];
        struct tm *rep_tm = localtime(&r.timestamp);
        strftime(rep_time, sizeof(rep_time), "%Y-%m-%d %H:%M:%S", rep_tm);

        printf("ID: %d | Inspector: %s\n", r.id, r.inspector);
        printf("Category: %s | Severity: %d\n", r.category, r.severity);
        printf("Location: X: %.2f, Y: %.2f\n", r.latitude, r.longitude);
        printf("Time: %s\n", rep_time);
        printf("Description: %s\n", r.description);
        printf("--------------------------------------------------\n");
        
        count++;
    }
    
    close(fd);

    if (count == 0) {
        printf("No reports found in district '%s'.\n", district);
    }
}

void log_action(const char *district, const char *role, const char *user, const char *action) {
    char path[512];
    snprintf(path, sizeof(path), "%s/logged_district", district);

    // Check if the role has write access before writing.
    struct stat file_stat;
    if (stat(path, &file_stat) == 0) {
        mode_t mode = file_stat.st_mode;
        int can_write = 0;
        
        if (strcmp(role, "manager") == 0 && (mode & S_IWUSR)) can_write = 1;
        if (strcmp(role, "inspector") == 0 && (mode & S_IWGRP)) can_write = 1; // Expected to be 0 based on 644
        
        if (!can_write) {
            fprintf(stderr, "Diagnostic: Role '%s' cannot write to logged_district. Action not logged.\n", role);
            return; // Refuse and return without crashing the whole program
        }
    }

    int fd = open(path, O_WRONLY | O_APPEND);
    if (fd != -1) {
        char buffer[256];
        // Formatting log entry
        int len = snprintf(buffer, sizeof(buffer), "%ld\n%s\n%s %s\n", (long)time(NULL), user, role, action);
        write(fd, buffer, len);
        close(fd);
    }
}

void add_report(const char *district, const char *role, const char *user) {
    char path[512];
    snprintf(path, sizeof(path), "%s/reports.dat", district);

    // 1. Check write permissions for reports.dat
    check_permissions(path, role, 0, 1, 0);

    // 2. Determine Report ID based on file size
    struct stat st;
    int next_id = 0;
    if (stat(path, &st) == 0) {
        next_id = st.st_size / sizeof(Report);
    }

    // 3. Initialize the Report struct
    Report new_report;
    // memset to zero out any padding bytes so garbage data isn't written to disk
    memset(&new_report, 0, sizeof(Report)); 
    
    new_report.id = next_id;
    new_report.timestamp = time(NULL);
    // The inspector name field is taken from the --user argument
    strncpy(new_report.inspector, user, INSPECTOR_LEN - 1);

    // 4. Prompt user for missing data matching the project's output format
    printf("X: ");
    scanf("%f", &new_report.latitude);
    
    printf("Y: ");
    scanf("%f", &new_report.longitude);
    clear_input_buffer(); 

    printf("Category (road/lighting/flooding/other): ");
    fgets(new_report.category, CATEGORY_LEN, stdin);
    new_report.category[strcspn(new_report.category, "\n")] = '\0'; // Strip newline

    printf("Severity level (1/2/3): ");
    scanf("%d", &new_report.severity);
    clear_input_buffer();

    printf("Description: ");
    fgets(new_report.description, DESC_LEN, stdin);
    new_report.description[strcspn(new_report.description, "\n")] = '\0'; // Strip newline

    // 5. Append to the binary file
    int fd = open(path, O_WRONLY | O_APPEND);
    if (fd == -1) {
        perror("Error opening reports.dat");
        return;
    }
    
    if (write(fd, &new_report, sizeof(Report)) != sizeof(Report)) {
        perror("Error writing record to reports.dat");
    }
    close(fd);

    // 6. Set permissions on reports.dat to 664 after creation if not already set
    chmod(path, 0664);

    // 7. Log the action
    log_action(district, role, user, "add");
    printf("Report added successfully.");

    notify_monitor(district, new_report.id);
}

void check_permissions(const char *filepath, const char *role, int req_read, int req_write, int req_exec) {
    struct stat file_stat;

    // Extract permission bits
    if (stat(filepath, &file_stat) == -1) {
        perror("Error: stat() failed");
        exit(1);
    }
    mode_t mode = file_stat.st_mode;
    int has_access = 1;

    // Check permissions based on the role. 
    if (strcmp(role, "manager") == 0) {
        if (req_read  && !(mode & S_IRUSR)) has_access = 0;
        if (req_write && !(mode & S_IWUSR)) has_access = 0;
        if (req_exec  && !(mode & S_IXUSR)) has_access = 0;
    } 
    else if (strcmp(role, "inspector") == 0) {
        if (req_read  && !(mode & S_IRGRP)) has_access = 0;
        if (req_write && !(mode & S_IWGRP)) has_access = 0;
        if (req_exec  && !(mode & S_IXGRP)) has_access = 0;
    } 
    else {
        fprintf(stderr, "Error: Invalid role '%s'\n", role);
        exit(1);
    }

    // Print an error and abort if the role does not have the required access
    if (!has_access) {
        fprintf(stderr, "Access Denied: Role '%s' lacks required permissions for %s.\n", role, filepath);
        exit(1);
    }
}

// Helper to create a file and set permissions explicitly
void create_file_with_perms(const char *filepath, mode_t mode) {
    int fd = open(filepath, O_CREAT | O_RDWR | O_APPEND, mode);
    if (fd != -1) {
        close(fd);
        // The program must set these permissions explicitly with chmod() when creating each file
        if (chmod(filepath, mode) != 0) {
            perror("chmod failed");
        }
    } else {
        perror("open failed");
    }
}

void init_district(const char *district) {
    char path_buffer[512];
    char symlink_name[512];

    // 1. Create the district directory
    if (mkdir(district, 0750) == -1) {
        if (errno != EEXIST) {
            perror("Failed to create district directory");
            exit(1);
        }
    }
    // Set permissions explicitly just in case it was created without the exact bits
    chmod(district, 0750);

    // 2. Initialize reports.dat
    snprintf(path_buffer, sizeof(path_buffer), "%s/reports.dat", district);
    create_file_with_perms(path_buffer, 0664);

    // 3. Initialize district.cfg
    snprintf(path_buffer, sizeof(path_buffer), "%s/district.cfg", district);
    create_file_with_perms(path_buffer, 0640);

    // 4. Initialize logged_district
    snprintf(path_buffer, sizeof(path_buffer), "%s/logged_district", district);
    create_file_with_perms(path_buffer, 0644);

    // 5. Create the symbolic link in the root of the running program
    // Pointing directly to the district's reports.dat
    snprintf(symlink_name, sizeof(symlink_name), "active_reports-%s", district);
    snprintf(path_buffer, sizeof(path_buffer), "%s/reports.dat", district);
    
    if (symlink(path_buffer, symlink_name) == -1) {
        if (errno != EEXIST) {
            perror("Failed to create symlink");
        }
    }
}

// ----------------------
// --- Main Execution ---
// ----------------------

int main(int argc, char *argv[]) {
    // 1. Verify Struct Size
    if (sizeof(Report) != 208) {
        printf("Error: Report struct size is %lu bytes, expected 208.\n", sizeof(Report));
        return 1;
    }

    // Variables to store parsed arguments
    char *role = NULL;
    char *user = "Unknown";
    char *command = NULL;
    char *district = NULL;
    char *extra_arg1 = NULL; // For report_id / threshold value / filter

    // 2. Parse Command-Line Arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--role") == 0 && i + 1 < argc) {
            role = argv[++i];
        } else if (strcmp(argv[i], "--user") == 0 && i + 1 < argc) {
            user = argv[++i];
        } else if (strncmp(argv[i], "--", 2) == 0) {
            // Identify action commands
            command = argv[i] + 2; // Read past "--"
            
            // District
            if (i + 1 < argc) {
                district = argv[++i]; 
            }
            
            // Check for trailing arguments
            if (i + 1 < argc && strncmp(argv[i+1], "--", 2) != 0) {
                extra_arg1 = argv[++i];
            }
        }
    }

    // 3. Validation
    if (!role || !command || !district) {
        fprintf(stderr, "Usage: %s --role <inspector|manager> [--user <name>] --<command> <district> [args...]\n", argv[0]);
        return 1;
    }

    // 4. Initialize files and directories
    init_district(district);

    // 5. Command Routing
    if (strcmp(command, "add") == 0) {
        printf("Executing ADD for district: %s (Role: %s, User: %s)\n", district, role, user);
        add_report(district, role, user);
        
    } 
    else if (strcmp(command, "list") == 0) {
        printf("Executing LIST for district: %s (Role: %s)\n", district, role);
        list_reports(district, role);
        
    } 
    else if (strcmp(command, "view") == 0) {
        if (!extra_arg1) {
            fprintf(stderr, "Error: view requires a report ID.\n");
            return 1;
        }
        printf("Executing VIEW for district: %s, ID: %s (Role: %s)\n", district, extra_arg1, role);
        view_report(district, role, atoi(extra_arg1));

    } 
    else if (strcmp(command, "remove_report") == 0) {
        if (!extra_arg1) {
            fprintf(stderr, "Error: remove_report requires a report ID.\n");
            return 1;
        }
        printf("Executing REMOVE REPORT for district: %s, ID: %s (Role: %s)\n", district, extra_arg1, role);
        remove_record(district, role, user, atoi(extra_arg1));

    } 
    else if (strcmp(command, "update_threshold") == 0) {
        if (!extra_arg1) {
            fprintf(stderr, "Error: update_threshold requires a value.\n");
            return 1;
        }
        printf("Executing UPDATE_THRESHOLD for district: %s, Value: %s (Role: %s)\n", district, extra_arg1, role);
        update_threshold(district, role, user, extra_arg1);

    } 
    else if (strcmp(command, "filter") == 0) {
        if (!extra_arg1) {
            fprintf(stderr, "Error: filter requires at least one condition.\n");
            return 1;
        }
        printf("Executing FILTER for district: %s, Condition: %s\n", district, extra_arg1);
        filter_reports(district, role, extra_arg1);
        
    } 
    else if (strcmp(command, "remove_district") == 0) {
        printf("Executing REMOVE DISTRICT for district: %s (Role: %s)\n", district, role);
        remove_district(district, role, user);
    }
    else {
        fprintf(stderr, "Error: Unknown command '%s'.\n", command);
        return 1;
    }

    return 0;
}