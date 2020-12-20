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
	printf(argv[0]);
	printf("\n");
	printf(argv[1]);
	printf("\n");
	printf(argv[2]);
	printf("\n");
	printf(argv[3]);
	printf("\n");
	int child_pid = fork();
	if (child_pid == -1) {
	    printf("Error forking!");
	    return 1;
	}
	
	if (child_pid == 0) {
		   // Replace current program with calling program
	    execv(command, &argv[3]);
	} else {
		   // We're in parent
		   wait(NULL);
		   printf("Child terminated");
	}

	return 0;
}
