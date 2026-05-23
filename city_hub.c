#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>

void start_monitor() {
    // 1. Create hub_mon child process and setup pipe
    pid_t pid_hub = fork();
    if(pid_hub < 0) {
        printf("Error: Failed to create child process. [hub_mon]\n");
        return;
    }
    if(pid_hub == 0) {
        int pfd[2];
        if(pipe(pfd) < 0) {
            printf("Error: Pipe creation was unsuccesful.\n");
            exit(1);
        }

        // 2. Create another child process and launch monitor
        pid_t pid = fork();
        if(pid < 0) {
            printf("Error: Failed to create child process. [modified_monitor]\n");
            exit(1);
        }
        if(pid == 0) {
            close(pfd[0]);
            if(dup2(pfd[1], 1) < 0) {
                perror("Error redirecting stdout to pipe");
                exit(1);
            }
            close(pfd[1]);

            execlp("./monitor_reports", "monitor_reports", NULL);
            perror("Error executing monitor_reports");
            exit(1);
        }
        // 3. Read from the pipe and write to stdout
        close(pfd[1]);
        char buffer[513];
        int size = 0;
        while((size = read(pfd[0], buffer, 512)) > 0) {
            buffer[size] = '\0';
            int shutdown = 0;
            if(!shutdown && strstr(buffer, "\n[Monitor] SIGINT received. Shutting down...\n") != NULL) {
                printf("Modified monitor process has shut down.\n");
                shutdown = 1;
            }
            write(STDOUT_FILENO, buffer, size);
        }
        close(pfd[0]);

        exit(0);
    }

    printf("Background hub_mon process started with PID %d.\n", pid_hub);
    return;
}

void calculate_scores(int num_districts, char** list_of_districts) {
    int pipes[num_districts][2];
    pid_t pids[num_districts];

    // 1. Create a scorer process and pipes for each district
    for(int i = 0; i < num_districts; i++) {
        if(pipe(pipes[i]) < 0) {
            perror("Error: Pipe creation was unsuccessful.");
            continue;
        }

        pids[i] = fork();
        if(pids[i] < 0) {
            perror("Error: Failed to create child process. [scorer]");
            continue;
        }

        if(pids[i] == 0) {
            close(pipes[i][0]);
            
            if(dup2(pipes[i][1], STDOUT_FILENO) < 0) {
                perror("Error redirecting stdout to pipe");
                exit(1);
            }
            close(pipes[i][1]);

            execlp("./scorer", "scorer", list_of_districts[i], NULL);
            perror("Error executing scorer");
            exit(1);
        } 
        else {
            close(pipes[i][1]);
        }
    }

    // 2. Collect all scorers' output and print combined report
    printf("\n--- Combined Workload Report ---\n");
    for(int i = 0; i < num_districts; i++) {
        char buffer[513];
        ssize_t bytes_read;
        
        printf(">> District: %s\n", list_of_districts[i]);
        
        while((bytes_read = read(pipes[i][0], buffer, 512)) > 0) {
            buffer[bytes_read] = '\0';
            write(STDOUT_FILENO, buffer, bytes_read); 
        }
        
        close(pipes[i][0]);
        waitpid(pids[i], NULL, 0); // Clean up the child process
    }
    printf("\n");
}

int main(int argc, char **argv) {
    if(argc < 2) {
        printf("Error: Argument count is incorrect.\n");
        return 0;
    }

    char *command = argv[1];

    if(strcmp(command, "start_monitor") == 0) {
        printf("Starting modified monitor.\n");
        start_monitor();
    }
    else if(strcmp(command, "calculate_scores") == 0) {
        if(argc < 3) {
            printf("Error: No districts provided for calculate_scores.\n");
            return 0;
        }
        printf("Calculating scores for all selected districts.\n");
        
        int num_districts = argc - 2;
        char **list_of_districts = &argv[2];
        
        calculate_scores(num_districts, list_of_districts);
    }
    else {
        printf("Incorrect command.\n");
    }
    return 0;
}