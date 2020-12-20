#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

// Usage: your_docker.sh run <image> <command> <arg1> <arg2> ...
int main(int argc, char *argv[]) {
	// Disable output buffering
	setbuf(stdout, NULL);

	// Uncomment this block to pass the first stage
	// 
	char *command = argv[3];
	int exit_code[2];
	pipe(exit_code);
	int child_pid = fork();
	if (child_pid == -1) {
	    printf("Error forking!");
	    return 1;
	}
	
	if (child_pid == 0) {
		   // Replace current program with calling program
	    int code = execv(command, &argv[3]);
		write(exit_code[1], code, sizeof(int));
	} else {
		   // We're in parent
		   wait(NULL);
		   int code = 0;
		   read(exit_code[0], code, sizeof(int));
		   return code;
	}

	return 0;
}
