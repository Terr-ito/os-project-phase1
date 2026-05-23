#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>

#include "city_manager.h"

typedef struct {
    char name[32];
    int total_score;
} InspectorWorkload;

int main(int argc, char **argv) {
    if (argc != 2) {
        printf("Error: scorer requires exactly one argument (district_id).\n");
        return 1;
    }

    char *district = argv[1];
    char filepath[256];
    
    snprintf(filepath, sizeof(filepath), "%s/reports.dat", district);

    int fd = open(filepath, O_RDONLY);
    if (fd < 0) {
        printf("Could not open data for district '%s'.\n", district);
        return 0; 
    }

    InspectorWorkload workloads[100]; 
    int num_inspectors = 0;
    Report r;

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        int found = 0;
        
        // Search if we already have this inspector in our array
        for (int i = 0; i < num_inspectors; i++) {
            if (strcmp(workloads[i].name, r.inspector) == 0) {
                workloads[i].total_score += r.severity; // Add severity 
                found = 1;
                break;
            }
        }
        
        // If new inspector add to array
        if (!found) {
            strncpy(workloads[num_inspectors].name, r.inspector, sizeof(workloads[num_inspectors].name) - 1);
            workloads[num_inspectors].name[sizeof(workloads[num_inspectors].name) - 1] = '\0';
            workloads[num_inspectors].total_score = r.severity;
            num_inspectors++;
        }
    }

    close(fd);

    // Print the final scores to stdout 
    if (num_inspectors == 0) {
        printf("No reports found in district '%s'.\n", district);
    } 
    else {
        for (int i = 0; i < num_inspectors; i++) {
            printf("  - Inspector: %-15s | Workload Score: %d\n", workloads[i].name, workloads[i].total_score);
        }
    }

    return 0;
}