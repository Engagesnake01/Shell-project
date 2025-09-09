# Customizable Compiler Flags
CFLAGS = -g3 -Wall -Wextra -Wconversion -Wcast-qual -Wcast-align -g
CFLAGS += -Winline -Wfloat-equal -Wnested-externs
CFLAGS += -pedantic -std=gnu99 -Werror -D_GNU_SOURCE

# Additional Macros
PROMPT = -DPROMPT

# Targets
TARGETS = 33sh 33noprompt

all: $(TARGETS)

33sh: sh.c jobs.c
	# Compile with the -DPROMPT macro
	$(CC) $(CFLAGS) $(PROMPT) -o 33sh sh.c jobs.c

33noprompt: sh.c jobs.c
	# Compile without the PROMPT macro
	$(CC) $(CFLAGS) -o 33noprompt sh.c jobs.c

clean:
	# Clean up generated executable files
	rm -f $(TARGETS)
