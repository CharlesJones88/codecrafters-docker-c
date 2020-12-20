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
		close(out[1]);
		close(err[1]);
	}
	else
	{
		close(out[1]);
		close(err[1]);
		// We're in parent
		wait(NULL);

		char reading_buf[1];
		while(read(out[0], reading_buf, STDOUT_FILENO) > 0)
		{
			write(STDOUT_FILENO, reading_buf, STDOUT_FILENO);
		}
		// while (read(err[0], reading_buf, STDERR_FILENO) > 0)
		// {
		// 	write(STDERR_FILENO, reading_buf, STDERR_FILENO);
		// }

		close(out[0]);
		close(err[0]);
		// return code;
	}

	return 0;
}
