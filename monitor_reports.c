#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>

volatile sig_atomic_t keep_running = 1;

void handle_sigint(int sig) {
    keep_running = 0;
}

void handle_sigusr1(int sig) {
    const char *msg = "\n[Monitor] Notice: A new report has been added!\n";
    write(STDOUT_FILENO, msg, strlen(msg));
}

int main() {

    setbuf(stdout, NULL);
    // 0. Check if another monitor is running for hub_mon
    FILE *check = fopen(".monitor_pid", "r");
    if(check != NULL) {
        int existing_pid;

        if(fscanf(check, "%d", &existing_pid) == 1) {
            char msg1[256];
            sprintf(msg1, "[hub_mon] ERROR: Another monitor (%d) is already running.\n", existing_pid);
            write(STDOUT_FILENO, msg1, strlen(msg1));
            fclose(check);
            exit(1);
        }

        fclose(check);
    }

    // 1. Create/Overwrite .monitor_pid with the current Process ID
    pid_t my_pid = getpid();
    FILE *pid_file = fopen(".monitor_pid", "w");
    if (pid_file == NULL) {
        printf("Error creating .monitor_pid.\n");
        exit(EXIT_FAILURE);
    }
    fprintf(pid_file, "%d\n", my_pid);
    fclose(pid_file);
    
    printf("[Monitor] Started successfully.\n");
    printf("[Monitor] PID %d written to .monitor_pid\n", my_pid);
    printf("[Monitor] Waiting for signals...\n");

    // 2. Set up the signal handlers
    struct sigaction sa_int, sa_usr1;

    // Configure SIGINT
    sa_int.sa_handler = handle_sigint;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;
    if (sigaction(SIGINT, &sa_int, NULL) == -1) {
        perror("Error binding SIGINT");
        exit(EXIT_FAILURE);
    }

    // Configure SIGUSR1
    sa_usr1.sa_handler = handle_sigusr1;
    sigemptyset(&sa_usr1.sa_mask);
    // sa_usr1.sa_flags = SA_RESTART; 
    sa_usr1.sa_flags = 0; 
    if (sigaction(SIGUSR1, &sa_usr1, NULL) == -1) {
        perror("Error binding SIGUSR1");
        exit(EXIT_FAILURE);
    }

    // 3. The Monitor Loop
    while (keep_running) {
        pause(); 
    }

    // 4. Shutdown Sequence (Only reached after SIGINT sets keep_running = 0)
    const char *msg2 = "\n[Monitor] SIGINT received. Shutting down...\n";
    write(STDOUT_FILENO, msg2, strlen(msg2));
    fflush(stdout);
    
    // 5. Delete the hidden PID file
    if (unlink(".monitor_pid") == 0) {
        printf("[Monitor] .monitor_pid successfully deleted.\n");
    } else {
        perror("Error deleting .monitor_pid");
    }

    return 0;
}