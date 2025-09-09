#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wait.h>
#include "./jobs.h"
#define _XOPEN_SOURCE 700

/**
 * Handle File Redirection
 *
 * This function is responsible for managing file redirection for input, output,
 * or append for a given file descriptor.
 *
 * Input:
 * file           The file to be redirected to the specified file descriptor.
 * file_descriptor The file descriptor (e.g., stdin, stdout) to be redirected.
 * flags          File open flags for redirection (e.g., O_RDONLY, O_CREAT).
 *
 * This function closes the specified file descriptor (if open) and opens the
 * file indicated by the 'file' parameter with the specified 'flags'. In case of
 * any errors during file handling, it prints an error message and exits the
 * program.
 */

// Declare the helper function to handle file redirection
void handle_file_redirection(const char *file, int file_descriptor, int flags) {
    // Check if a file is specified
    if (*file) {
        // Close the file descriptor (e.g., stdin, stdout) if it's open
        if (close(file_descriptor) == -1) {
            perror("close error");
            exit(1);
        }

        // Open the specified file with the given flags and permissions
        if (open(file, flags, 0666) == -1) {
            perror(file);
            exit(1);
        }
    }
}

/**
 * ignoreSignals: Set signal handlers to ignore specific signals.
 *
 * This function is responsible for setting the signal handlers to ignore
 * specific signals such as SIGINT, SIGTSTP, and SIGTTOU. By ignoring these
 * signals, the program can prevent them from interrupting its execution or
 * stopping background processes.
 *
 * input: None
 *
 * output: None
 */

// Function to ignore specific signals
void ignoreSignals() {
    // Ignore SIGINT
    if (signal(SIGINT, SIG_IGN) == SIG_ERR) {
        perror("signal(SIGINT)");
        exit(1);
    }

    // Ignore SIGTSTP
    if (signal(SIGTSTP, SIG_IGN) == SIG_ERR) {
        perror("signal(SIGTSTP)");
        exit(1);
    }

    // Ignore SIGTTOU
    if (signal(SIGTTOU, SIG_IGN) == SIG_ERR) {
        perror("signal(SIGTTOU)");
        exit(1);
    }
}

void parse(char buffer[1024], char *tokens[512], char *argv[512],
           char input_file[512], char output_file[512], char append_file[512]);

void changeDirectory(char *tokens[512]);
void createSymbolicLink(char *tokens[512]);
void removeFileCommand(char *tokens[512]);
void jobsHelper(char *tokens[512]);
void background(char *tokens[512]);
void foreground(char *tokens[512]);

// this is a helper function that checks if the current token is an output
// redirect token
int output_redirect(char *token) {
    return (!strcmp(token, ">") || !strcmp(token, ">>"));
}
// this is a helper function that checks if the current token is an input
// redirect token
int input_redirect(char *token) { return (!strcmp(token, "<")); }

void reap(void);
void waitForForeground(pid_t c_pid);

job_list_t *elements_from_jobs;

// used for current command in handler and fork
char *command;

// used to check for bg process
int is_bg = 0;

// used to set jids
int cur_jid;

/*
 * This function parses through a buffer and fills in multiple variables
 *
 * buffer - an array of chars holding the input
 * tokens - the buffer after being parsed, separated by word
 * argv - similar to the buffer except that the first command element will
 *        is not an absolute path
 * input_file - contains an input file, if needed
 * output_file - contains an output file, if needed
 * append_file - contains an output (append) file, if needed
 *
 * returns nothing
 */

void parse(char buffer[1024], char *tokens[512], char *argv[512],
           char input_file[512], char output_file[512], char append_file[512]) {
    char *token = strtok(buffer, " \t\n");
    int i = 0;

    // zero out at start of new line
    is_bg = 0;

    // if previous token is a redirect symbol; -1 if not, 0 for output,
    // 1 for input, 2 for append
    int last_redirect = -1;

    // set buffer = null after first run
    buffer = NULL;

    // fill token array
    while (token != NULL && i < 512) {
        // is the current token a redirect?
        int is_cur_output_redir = output_redirect(token);
        int is_cur_input_redir = input_redirect(token);

        // whether error occurred; exit parse cleanly
        int error_occurred = 0;

        // Check if there was a redirection symbol in the previous tokens
        if (last_redirect != -1) {
            // Determine the type of redirection: 0 for output, 1 for input, -1
            // for none
            int redirect_type =
                is_cur_output_redir ? 0 : (is_cur_input_redir ? 1 : -1);

            // Check if there was an actual redirection symbol
            if (redirect_type != -1) {
                // Define error messages for output and input redirection
                const char *error_messages[] = {
                    "syntax error: output file is a redirection symbol",
                    "syntax error: input file is a redirection symbol"};

                // Print the appropriate error message to stderr
                fprintf(stderr, "%s\n", error_messages[redirect_type]);
                // Set the error_occurred flag to indicate an error
                error_occurred = 1;
            } else {
                // Placeholder tokens for input, output (normal), and output
                // (append)
                const char *file_tokens[] = {token, token, token};
                // Copy the current token to the corresponding file variable
                // based on the last redirection type
                strcpy((char *[]){input_file, output_file,
                                  append_file}[last_redirect],
                       file_tokens[last_redirect]);

                // Reset last_redirect to -1
                last_redirect = -1;
                // Move to the next token in the buffer
                token = strtok(buffer, " \t\n");
                continue;
            }
        }

        // Check for input file redirection
        if (is_cur_input_redir) {
            // If an input file redirection is detected
            if (*input_file) {
                fprintf(stderr, "syntax error: multiple input files\n");
                error_occurred = 1;
            } else {
                // Check for the next token to be the input file
                token = strtok(NULL, " \t\n");
                if (token == NULL) {
                    fprintf(stderr,
                            "syntax error: missing input file after '<'\n");
                    error_occurred = 1;
                } else {
                    // Store the input file name
                    strcpy(input_file, token);
                }
            }
        }

        // Check for output file redirection
        if (is_cur_output_redir) {
            // If output redirection was already attempted
            if (*output_file || *append_file) {
                fprintf(stderr, "syntax error: multiple output files\n");
                error_occurred = 1;
            } else {
                // Look for the next token after the output redirection symbol
                token = strtok(NULL, " \t\n");

                if (token == NULL) {
                    fprintf(stderr,
                            "syntax error: missing output file after '>' or "
                            "'>>'\n");
                    error_occurred = 1;
                } else {
                    // Check if it's a regular output redirection or append
                    if (strcmp(token, ">") == 0) {
                        last_redirect = 0;              // Output redirection
                        token = strtok(NULL, " \t\n");  // Get the file name
                    } else if (strcmp(token, ">>") == 0) {
                        last_redirect = 2;              // Append redirection
                        token = strtok(NULL, " \t\n");  // Get the file name
                    }

                    if (token == NULL) {
                        fprintf(stderr,
                                "syntax error: missing output file name after "
                                "'>' or '>>'\n");
                        error_occurred = 1;
                    } else {
                        // Store the output file name based on the redirection
                        // type
                        if (last_redirect == 0) {
                            strcpy(output_file, token);  // Output redirection
                        } else if (last_redirect == 2) {
                            strcpy(append_file, token);  // Append redirection
                        }
                    }
                }
            }
        }

        if (error_occurred) {
            // Clear the tokens array
            for (size_t i = 0; i < 512; i++) {
                tokens[i] = NULL;
                argv[i] = NULL;
            }
        }

        // Set token in the array, considering the last symbol is not a
        // redirection
        tokens[i] = (last_redirect == -1) ? token : NULL;

        // Set argv[0] correctly
        char *finalpath = strrchr(tokens[i], '/');  // Find the last '/'
        argv[i] =
            (i == 0) ? (finalpath ? finalpath + 1 : tokens[i]) : tokens[i];

        // move to next token and index
        token = strtok(buffer, " \t\n");
        i++;
    }

    if ((input_file[0] != '\0' || output_file[0] != '\0' ||
         append_file[0] != '\0') &&
        tokens[0] == NULL) {
        fprintf(stderr, "error: redirects with no command\n");
    }

    // Check for background process in a different way
    if (i > 0) {
        if (strcmp(tokens[i - 1], "&") == 0) {
            // Found a background operator at the end
            is_bg = 1;
            // Remove the background operator from tokens and argv
            tokens[i - 1] = 0;
            argv[i - 1] = 0;
        }
    }
    return;
}

/*
 * changeDirectory changes us into the directory; lineElements come from the
 * parsed buffer; doesn't output anything
 */

void changeDirectory(char *lineElements[512]) {
    // Get the first token, which should be the command name
    char *tester = lineElements[0];

    int isCdCommand = strcmp(tester, "cd") == 0;

    if (isCdCommand) {
        char *targetDirectory = lineElements[1];
        int noDirectoryProvided = targetDirectory == NULL;
        int tooManyArguments = lineElements[2] != NULL;

        if (noDirectoryProvided) {
            // Print an error message for missing directory
            fprintf(stderr, "Error: Syntax - Use 'cd <directory>'\n");
        } else if (tooManyArguments) {
            // Print an error message for too many arguments
            fprintf(stderr, "Error: Too many arguments for 'cd'\n");
        } else {
            int result = chdir(targetDirectory);
            if (result == -1) {
                // If chdir fails, report the error
                perror("changeDirectory");
            }
        }
    }
}

/*
 * createSymbolicLink creates link with file; input is tokens, which is the
 * parsed buffer; doesn't output anything
 */

void createSymbolicLink(char *elements[512]) {
    // Get the command name from the elements array
    char *Name = elements[0];

    // Check if the command is "ln"
    if (strcmp(Name, "ln") == 0) {
        // Get the source and destination paths
        char *from = elements[1];
        char *to = elements[2];

        // Check if the destination file is not provided
        if (from == NULL) {
            // Print an error message for missing destination
            fprintf(stderr, "Error: Invalid syn, use 'ln <source> <dest'.\n");
        } else if (elements[3] != NULL) {
            // Check if there are too many arguments
            fprintf(stderr, "Error: Too many arguments for 'ln'.\n");
        } else {
            // Create a symbolic link and check for errors
            int result = symlink(from, to);
            if (result == -1) {
                // If symlink fails, report the error
                perror("createSymbolicLink");
            }
        }
    }
}

/*
 * removeFileCommand removes file from system; input is array of args which is
 the parsed buffer; doesn't output anything
 */

// Function for removing a file
void removeFileCommand(char *array_of_arguments[512]) {
    char *lineName = array_of_arguments[0];
    // Check if the command is "rm"
    if (strcmp(lineName, "rm") != 0) {
        // If not "rm" command, do nothing
        return;
    }
    char *relPath = array_of_arguments[1];
    // Check if the file path is not provided
    if (relPath == NULL) {
        fprintf(stderr, "Error: Invalid syntax. Use 'rm <file>'.\n");
        return;
    }
    // Check if there are too many arguments
    if (array_of_arguments[2] != NULL) {
        fprintf(stderr, "Error: Too many arguments for 'rm'.\n");
        return;
    }
    // Remove the file and check for errors
    if (unlink(relPath) == -1) {
        perror("removeFile");
    }
}

/*
 * This function prints a list of jobs and their status
 * input: elements--the parsed buffer
 * output: doesn't return anything, but lists the jobs and respective status
 */

void jobsHelper(char *elements[512]) {
    // Check for syntax errors
    if (elements[1] != NULL) {
        fprintf(stderr, "jobs: too many arguments\n");
        return;
    }
    // List the jobs
    jobs(elements_from_jobs);
}

/**
 * Resume a background job specified by its job identifier.
 *
 * This function checks the provided job identifier, which should start with
 * '%', to locate the corresponding background job in the job list. If the job
 * is found, its status is updated to RUNNING, and a SIGCONT signal is sent to
 * the job's associated process to resume its execution.
 *
 * Inputs: An array of strings containing the command and its arguments.
 *               tokens[1] should contain the job identifier (e.g., "%2")
 *
 * Output: None. The function prints appropriate error or status messages to
 *         the standard error output as needed, without returning any value
 */

void background(char *tokens[512]) {
    // Check if an argument is provided
    if (tokens[1] == NULL) {
        fprintf(stderr, "bg: missing job identifier\n");
        return;
    }

    // Extract the job identifier from the argument
    char *jobIdentifier = tokens[1];

    // Check if the job identifier starts with '%'
    if (jobIdentifier[0] != '%') {
        fprintf(stderr, "bg: invalid job identifier format\n");
        return;
    }

    // Extract the job number from the identifier
    int jobNum = atoi(&jobIdentifier[1]);

    // Find the process ID (PID) associated with the job
    pid_t pid = get_job_pid(elements_from_jobs, jobNum);

    if (pid != -1) {
        // Job found: update status and resume
        if (update_job_pid(elements_from_jobs, pid, RUNNING) == -1) {
            fprintf(stderr, "bg: failed to update job status\n");
            return;
        }

        if (kill(-pid, SIGCONT) == -1) {
            perror("kill");
            return;
        }
    } else {
        // Job not found
        fprintf(stderr, "bg: job not found\n");
    }
}

/**
 * Run a background job in the foreground and manage its status.
 *
 * This function allows a background job to be moved to the foreground and
 * monitors its execution. It handles the following tasks:
 *
 * 1. Checks the syntax and input to ensure a valid job identifier is provided.
 * 2. Retrieves the job number and associated process ID (PID) of the job.
 * 3. Removes the job from the job list and updates the current job ID.
 * 4. Sends a SIGCONT signal to the job to resume its execution.
 * 5. Sets the terminal control group to the job's process group.
 * 6. Waits for the job to change its status, whether it is terminated by a
 *    signal or suspended.
 * 7. Restores the terminal control group to the original process group.
 * 8. Prints status messages based on the job's final status.
 *
 * Input:
 * - tokens[512]: An array of command tokens, where tokens[1] is expected to
 *   contain the job identifier in the format "%n," where n is a positive
 * integer.
 *
 * Output:
 * This function does not return a value but prints status messages based on
 * the job's execution status. It also updates the job list and the current job
 * ID if needed.
 */

void foreground(char *tokens[512]) {
    int jobNum;
    pid_t pid;
    if ((tokens[1] != 0) && tokens[1][0] == '%') {
        if (tokens[1][1] != 0) {
            // automatically error checked in subsequent if statement
            jobNum = atoi(&tokens[1][1]);
            pid = get_job_pid(elements_from_jobs, jobNum);

            // found job
            if (pid != -1) {
                remove_job_pid(elements_from_jobs, pid);
                cur_jid -= 1;

                if (kill(-pid, SIGCONT) == -1) {
                    perror("kill");
                    return;
                }

                if (tcsetpgrp(0, pid) == -1) {
                    perror("tcsetpgrp setup");
                    exit(1);
                }

                int status;
                waitpid(pid, &status, WUNTRACED);

                if (tcsetpgrp(0, getpgrp()) == -1) {
                    perror("tcsetpgrp reset");
                    exit(1);
                }

                if (WIFSIGNALED(status)) {
                    /* if (printf("[%d] (%d) terminated by signal %d\n", jobNum,
                        pid, WTERMSIG(status)) < 0) {
                        perror("writing error: ");
                    } */
                    if (printf("(%d) terminated by signal %d\n", pid,
                               WTERMSIG(status)) < 0) {
                        perror("writing error: ");
                    }
                } else if (WIFSTOPPED(status)) {
                    if (add_job(elements_from_jobs, cur_jid, pid, STOPPED,
                                command) == -1) {
                        fprintf(stderr, "add_job fg failed\n");
                    }
                    if (printf("[%d] (%d) suspended by signal %d\n", cur_jid,
                               pid, WSTOPSIG(status)) < 0) {
                        perror("writing error: ");
                    }

                    cur_jid++;
                }

            } else {
                fprintf(stderr, "fg: job not found\n");
            }
        } else {
            fprintf(stderr,
                    "fg: syntax error integer expected after percent \n");
        }
    } else {
        fprintf(stderr, "fg: syntax error\n");
    }
}

/**
 * Reaps child processes and updates job information.
 *
 * This function reaps child processes with specific options
 * (WNOHANG | WUNTRACED | WCONTINUED) and updates job information based on
 * their exit status or signals.
 *
 * input: None
 *
 * output: None
 *
 *
 * **/

void reap(void) {
    int status;
    int jid;
    int pid;

    // Iterate over child processes
    do {
        pid = waitpid(-1, &status, WNOHANG | WUNTRACED | WCONTINUED);

        if (pid > 0) {
            // Get the job ID associated with the child process
            jid = get_job_jid(elements_from_jobs, pid);

            // Check if the child process has associated job information
            if (jid != -1) {
                if (WIFEXITED(status)) {
                    // Child process exited
                    remove_job_pid(elements_from_jobs,
                                   pid);  // Remove the job from the list
                    fprintf(stdout,
                            "[%d] (%d) terminated with exit status %d\n", jid,
                            pid, WEXITSTATUS(status));
                } else if (WIFSIGNALED(status)) {
                    // Child process terminated by a signal
                    remove_job_pid(elements_from_jobs,
                                   pid);  // Remove the job from the list
                    fprintf(stdout, "[%d] (%d) terminated by signal %d\n", jid,
                            pid, WTERMSIG(status));
                } else if (WIFSTOPPED(status)) {
                    // Child process was suspended by a signal
                    update_job_pid(elements_from_jobs, pid,
                                   STOPPED);  // Update job status
                    fprintf(stdout, "[%d] (%d) suspended by signal %d\n", jid,
                            pid, WSTOPSIG(status));
                } else if (WIFCONTINUED(status)) {
                    // Child process was resumed
                    update_job_pid(elements_from_jobs, pid,
                                   RUNNING);  // Update job status
                    fprintf(stdout, "[%d] (%d) resumed\n", jid, pid);
                }
                // Add more conditions as needed
            }
        }
    } while (pid > 0);
}

/**
 * Wait for the child process to change state (e.g., terminate or stop).
 *
 * input: childPid The process ID of the child to wait for.
 *        childStatus A pointer to an integer where the child's exit status will
 * be stored. output: 0 on success, -1 on failure.
 */

int waitForChildProcess(pid_t childPid, int *childStatus) {
    // Wait for the child process to change state (e.g., terminate or stop)
    if (waitpid(childPid, childStatus, WUNTRACED) == -1) {
        perror("Error: Failed to wait for child process");
        return -1;  // Return an error code if waiting fails
    }
    return 0;  // Return success if waiting succeeds
}

/**
 * Reset the terminal control group to the parent process group.
 * input: none
 * output: 0 on success, -1 on failure.
 */

int setTerminalControlGroup() {
    // Reset the terminal control group to the parent process group
    if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
        perror("Error: Failed to reset terminal control");
        return -1;  // Return an error code if resetting fails
    }
    return 0;  // Return success if resetting succeeds
}

/**
 * Handle the status of the child process (terminated or stopped)
 *
 * input: childPid The process ID of the child whose status is being handled
 *        status The exit status of the child process
 *        command The command associated with the child process
 * output: none
 */

void handleChildStatus(pid_t childPid, int status) {
    // Handle the status of the child process (terminated or stopped)
    if (WIFSIGNALED(status)) {
        // If the child process was terminated by a signal, print the message
        fprintf(stderr, "[%d] terminated by signal %d\n", (int)childPid,
                WTERMSIG(status));
    } else if (WIFSTOPPED(status)) {
        // If the child process was stopped by a signal, print the message
        add_job(elements_from_jobs, cur_jid, childPid, STOPPED, command);
        fprintf(stdout, "[%d] (%d) suspended by signal %d\n", cur_jid,
                (int)childPid, WSTOPSIG(status));
        cur_jid++;
    }
}

/*
 * Function: waitForForeground
 * -----------------------
 * Waits for a child process with the provided 'childPid' to change its state
 * (e.g., terminate or stop). Upon a state change, this function prints a
 * message indicating whether the child process was terminated by a signal
 * or suspended by a signal, and it associates the message with the given
 * 'command'.
 *
 * Parameters:
 *   childPid (pid_t): The process ID of the child process to wait for.
 *   command (char *): The command associated with the child process.
 *
 * Returns:
 *   This function does not return a value. It prints messages based on the
 *   child process status.
 */

void waitForForeground(pid_t childPid) {
    int status;
    // Wait for the child process status and store it in the 'status' variable
    if (waitForChildProcess(childPid, &status) == 0) {
        // If waiting successful, proceed to handle the child process status
        if (setTerminalControlGroup() == 0) {
            // If resetting terminal control group successful, handle the status
            handleChildStatus(childPid, status);
        }
    }
}

/*
 * Function: int main()
 * ---------------------
 * The main function of a simple shell program, referred to as "33sh."
 * This function implements a Read-Eval-Print Loop (REPL) for a basic shell.
 * It takes user input, parses it into command tokens and arguments, and
 * executes built-in commands or external programs using fork and execv.
 *
 * Inputs:
 *   - User input from the command line.
 *
 * Outputs:
 *   - Executes commands and performs the associated actions.
 *   - Returns 0 upon successful execution and cleanup.
 *
 * Flow of the Function:
 *   1. Initializes the job list and sets up signal handling.
 *   2. Enters a while(1) loop for the REPL.
 *   3. Reads user input and parses it into tokens and arguments.
 *   4. Checks if the command is a built-in command (e.g., cd, ln, rm, exit,
 * jobs, fg, bg) and executes the associated function.
 *   5. If the command is not built-in, forks a new process to execute external
 * programs.
 *   6. Handles file redirection for input, output, and append.
 *   7. Resets signal handling for the child process.
 *   8. Executes the command using execv.
 *   9. If the command is a background process, adds it to the job list.
 *  10. If the command is a foreground process, waits for it to complete.
 *  11. Reaps zombie processes to avoid defunct processes.
 *  12. Continues the REPL loop.
 *  13. Cleans up the job list and exits the program upon user request or EOF.
 *
 *
 * */

int main() {
    // Initialize the job list
    elements_from_jobs = init_job_list();
    cur_jid = 1;
    // Ignore specific signals
    ignoreSignals();

    // REPL
    ssize_t readed_input = 1;
    char *tokens[512];
    char *argv[512];
    char input_file[512];
    char output_file[512];
    char append_file[512];

    while (1) {
        // FOR EACH TIME THE WHILE LOOP RUNS, set back to 0 to clear prior
        int i;
        for (i = 0; i < 512; i++) {
            tokens[i] = NULL;
            argv[i] = NULL;
            input_file[i] = 0;
            output_file[i] = 0;
            append_file[i] = 0;
        }
        char buffer[1024] = {0};

        // SETSUPS ACTUAL PROMPT (./33sh INPUT PROMPT TERMINAL)

#ifdef PROMPT
        const char *prompt = "33sh> ";
        for (int i = 0; prompt[i] != '\0'; i++) {
            if (putchar(prompt[i]) == EOF) {
                perror("writing error: ");
                break;
            }
        }
        if (fflush(stdout) < 0) {
            perror("error: ");
        }

#endif

        // read line
        readed_input = read(0, buffer, 1024);  // file desc for stdin is 0

        if (readed_input < 0) {  // failure or escape
            perror("read error: ");
            cleanup_job_list(elements_from_jobs);
            return 1;
        }
        if (readed_input == 0) {
            cleanup_job_list(elements_from_jobs);
            return 0;
        }
        // 0 ender;
        buffer[readed_input] = 0;
        parse(buffer, tokens, argv, input_file, output_file, append_file);

        command = tokens[0];
        // Check if a valid command exists
        if (command != NULL) {
            // Define a structure to associate command names with their
            // corresponding functions
            typedef struct {
                const char *name;
                void (*function)(char *tokens[512]);
            } CommandEntry;

            CommandEntry commandEntries[] = {
                {"cd", changeDirectory},     // Associate "cd" command with
                                             // changeDirectory function
                {"ln", createSymbolicLink},  // Associate "ln" command with
                                             // createSymbolicLink function
                {"rm", removeFileCommand},   // Associate "rm" command with
                                             // removeFileCommand function
                {"exit", NULL},  // Special handling for "exit" command (no
                                 // associated function)
                {"jobs", jobsHelper},  // Associate "jobs" command with
                                       // jobsHelper function
                {"fg",
                 foreground},  // Associate "fg" command with foregroud function
                {"bg",
                 background}  // Associate "bg" command with background function
            };

            int numCommands =
                sizeof(commandEntries) / sizeof(commandEntries[0]);
            int isBuiltInCommand = 0;

            // Iterate through the command entries
            for (int i = 0; i < numCommands; i++) {
                if (strcmp(command, commandEntries[i].name) == 0) {
                    if (commandEntries[i].function != NULL) {
                        // Execute the associated function for built-in commands
                        commandEntries[i].function(tokens);
                        isBuiltInCommand = 1;
                    } else if (i == 3) {
                        // Special handling for "exit" command: cleanup job list
                        // and exit
                        cleanup_job_list(elements_from_jobs);
                        return 0;
                    }
                }
            }

            // If the command is not a built-in command
            if (!isBuiltInCommand) {
                // Handle other commands or execute external programs
                // ...
                pid_t c_pid;
                if ((c_pid = fork()) == 0) {
                    // Set the process group ID (setpgid) for the current
                    // process
                    if (setpgid(0, 0) == -1) {
                        perror("setpgid");
                        exit(1);
                    }

                    // Set the signal receiver if it's a foreground process
                    if (!is_bg) {
                        if (tcsetpgrp(0, getpgrp()) == -1) {
                            perror("tcsetpgrp setup");
                            exit(1);
                        }
                    }

                    // Handle file redirection for input, output, and append
                    // The helper function is called to handle each type of
                    // redirection
                    handle_file_redirection(
                        input_file, 0, O_RDONLY);  // Input file redirection
                    handle_file_redirection(
                        output_file, 1,
                        O_CREAT | O_TRUNC |
                            O_WRONLY);  // Output file redirection
                    handle_file_redirection(
                        append_file, 1,
                        O_CREAT | O_APPEND |
                            O_WRONLY);  // Append file redirection

                    // Reset signals to default behavior
                    signal(SIGINT, SIG_DFL);
                    signal(SIGTSTP, SIG_DFL);
                    signal(SIGTTOU, SIG_DFL);

                    // Execute the command using execv
                    if (execv(command, argv) == -1) {
                        // Handle execv error
                        perror("execv");
                        exit(1);
                    }
                }

                if (is_bg) {
                    if (add_job(elements_from_jobs, cur_jid, c_pid, RUNNING,
                                command) == -1) {
                        fprintf(stderr, "add_job failed\n");
                    }
                    if (printf("[%d] (%d)\n", cur_jid, c_pid) < 0) {
                        perror("writing error: ");
                    }
                    cur_jid++;
                } else {
                    // handle waiting signals for foreground process
                    waitForForeground(c_pid);
                }
            }
        }
        // clean up clean up everybody clean up!
        reap();
    }
    cleanup_job_list(elements_from_jobs);
    EXIT_SUCCESS;
    return 0;
}
