#ifndef CITY_MANAGER_H
#define CITY_MANAGER_H

#include <time.h>
#include <sys/types.h>

// --- Macros ---
#define INSPECTOR_LEN 32
#define CATEGORY_LEN 16
#define DESC_LEN 136

// --- Data Structures ---
typedef struct {
    int id;                         // 4 bytes
    char inspector[INSPECTOR_LEN];  // 32 bytes
    float latitude;                 // 4 bytes
    float longitude;                // 4 bytes
    char category[CATEGORY_LEN];    // 16 bytes
    int severity;                   // 4 bytes
    time_t timestamp;               // 8 bytes
    char description[DESC_LEN];     // 136 bytes
} Report; // Total: 208 bytes

// --- Core Command Prototypes ---
void add_report(const char *district, const char *role, const char *user);
void list_reports(const char *district, const char *role);
void view_report(const char *district, const char *role, int report_id);
void remove_record(const char *district, const char *role, const char *user, int report_id);
void update_threshold(const char *district, const char *role, const char *user, const char *value);
void filter_reports(const char *district, const char *role, const char *condition);
void remove_district(const char *district, const char *role, const char *user);


// --- AI-Assisted Filter Prototypes ---
int parse_condition(const char *input, char *field, char *op, char *value);
int match_condition(Report *r, const char *field, const char *op, const char *value);

// --- Utility/Helper Prototypes ---
void check_permissions(const char *filepath, const char *role, int req_read, int req_write, int req_exec);
void mode_to_string(mode_t mode, char *str);
void clear_input_buffer();
void notify_monitor(const char *district, int report_id);
void create_file_with_perms(const char *filepath, mode_t mode);
void init_district(const char *district);

// Helper to append actions to the logged_district file
void log_action(const char *district, const char *role, const char *user, const char *action);

#endif