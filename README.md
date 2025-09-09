```
 ____  _          _ _   ____
/ ___|| |__   ___| | | |___ \
\___ \| '_ \ / _ \ | |   __) |
 ___) | | | |  __/ | |  / __/
|____/|_| |_|\___|_|_| |_____|
```


Structure of program:
The 33sh program is a simple shell implementation that supports basic shell 
functionalities. File Redirection Handling: The program handles input, output, 
and append file redirection using the handle_file_redirection function. Signal 
Handling: Signal handling is implemented to ignore signals such as 
SIGINT, SIGTSTP, and SIGTTOU. The ignoreSignals function sets the 
corresponding signal handlers to SIG_IGN (ignore). Command Parsing: The parse 
function parses the input command line, separating it into tokens and 
identifying input and output redirection. It also handles background processes. 
Built-in Commands: The program supports several built-in commands such as cd, 
ln, rm, exit, jobs, fg, and bg. 

Job Control: job control features are implemented for background (bg) and 
foreground (fg) processes. The program maintains a job list using the jobs.h 
header. Child Process Handling: The reap function reaps child processes, 
updating the job information based on exit status or signals. Foreground Process 
Execution: The waitForForeground function handles foreground process 
execution, setting terminal control groups and waiting for the child process 
to change its state. Error Handling: The program includes error handling 
for file operations, system calls, and command execution.

Bugs:
No known bugs within the scope of the assignment itself

Extra features:
Only limited to those delineated in the Shell 2 handout 

How to Compile:
The make 33sh command compiles the shell (33sh) with the PROMPT macro defined, 
which includes the prompt in the shell. The make 33noprompt command compiles the 
shell (33noprompt) without the PROMPT macro, which means the shell will not 
include a prompt.The make clean command removes the generated executable files 
(33sh and 33noprompt). Ensure that you have the necessary dependencies installed 
and that your environment includes the make utility.

As explained before...
The program can be compiled using the Makefile, which provides 
instructions for building two targets: 33sh and 33noprompt. This Makefile 
provides a way to compile C contained in the sh.c source file 
into two different executables: 33sh and 33noprompt. 
It uses customizable compiler flags and macros to control the compilation 
process. To compile the shell program with the prompt, you can simply run make, 
which will build 33sh. To compile the program without the prompt, 
you can run make 33noprompt. To clean up generated files, you can run make 
clean. The Makefile allows us to easily control the compilation options by 
defining or undefining macros and by specifying various compiler flags. 
This flexibility simplifies the process of building and managing 
configurations of our C-program
