#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

// Usage: your_docker.sh run <image> <command> <arg1> <arg2> ...
int main(int argc, char *argv[])
{
	// Disable output buffering
	setbuf(stdout, NULL);

	// Uncomment this block to pass the first stage
	//
	char *command = argv[3];
	int fd[2];
	int code = 0;
	pipe(fd);
	int child_pid = fork();
	if (child_pid == -1)
	{
		printf("Error forking!");
		return 1;
	}

	if (child_pid == 0)
	{
		// Replace current program with calling program
		close(fd[0]);
		code = execv(command, &argv[3]);
		write(fd[1], &code, sizeof(code));
		close(fd[1]);
	}
	else
	{
		close(fd[1]);
		// We're in parent
		wait(NULL);
		read(fd[0], &code, sizeof(code));
		close(fd[0]);
		return code;
	}

	return 0;
}
