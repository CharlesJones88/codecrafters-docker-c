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
	int out[2];
	int err[2];
	int code = 0;
	pipe(out);
	pipe(err);
	int child_pid = fork();
	if (child_pid == -1)
	{
		printf("Error forking!");
		return 1;
	}

	if (child_pid == 0)
	{
		// Replace current program with calling program
		close(out[0]);
		close(err[0]);
		dup2(out[1], STDOUT_FILENO);
		dup2(err[1], STDERR_FILENO);
		execv(command, &argv[3]);
		// write(fd[1], &code, sizeof(code));
	}
	else
	{
		close(out[1]);
		close(err[1]);
		// We're in parent
		read(out[0], &code, STDOUT_FILENO);
		close(out[0]);
		close(err[0]);
		wait(NULL);
		// close(fd[0]);
		// return code;
	}

	return 0;
}
