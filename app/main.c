#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <sched.h>
#include <sys/types.h>
#include <sys/syscall.h>

#if !defined(CLONE_NEWPID)
#define CLONE_NEWPID 0x20000000
#endif

struct clone_args {
	char *command;
	char **argv;
	int (*out)[2];
	int (*err)[2];
};

int worker(void *arg)
{
	struct clone_args *args = (struct clone_args*)args;
	close((*args->out)[0]);
	close((*args->err)[0]);
	dup2((*args->out)[1], STDOUT_FILENO);
	dup2((*args->err)[1], STDERR_FILENO);
	execv(args->command, &args->argv[3]);
	close((*args->out)[1]);
	close((*args->err)[1]);
	return 0;
}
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
	pipe(out);
	pipe(err);

	if (access("/tmp/docker_env", F_OK) != 0)
	{
		if (mkdir("/tmp/docker_env/", 0777) != 0)
		{
			perror("mkdir");
			return 1;
		}
		if (mkdir("/tmp/docker_env/usr", 0777) != 0)
		{
			perror("mkdir");
			return 1;
		}
		if (mkdir("/tmp/docker_env/usr/local", 0777) != 0)
		{
			perror("mkdir");
			return 1;
		}
		if (mkdir("/tmp/docker_env/usr/local/bin", 0777) != 0)
		{
			perror("mkdir");
			return 1;
		}
	}

	system("cp /usr/local/bin/docker-explorer /tmp/docker_env/usr/local/bin/");

	chdir("/tmp/docker_env");
	if (chroot("/tmp/docker_env") != 0)
	{
		perror("chroot /tmp/docker_env");
		return 1;
	}

	char stack[8192];
	struct clone_args args;
	args.command = command;
	args.argv = argv;
	args.out = &out;
	args.err = &err;
	int child_pid = clone(worker, stack + sizeof(stack), CLONE_NEWPID, (void*)&args);
	if (child_pid == -1)
	{
		printf("Error forking!");
		return 1;
	}

	// if (child_pid == 0)
	// {
	// 	// Replace current program with calling program

	// }
	// else
	// {
	close(out[1]);
	close(err[1]);
	// We're in parent

	char std_out[1];
	while (read(out[0], std_out, STDOUT_FILENO) > 0)
	{
		write(STDOUT_FILENO, std_out, STDOUT_FILENO);
	}
	char std_err[1];
	while (read(err[0], std_err, STDERR_FILENO) > 0)
	{
		write(STDERR_FILENO, std_err, STDERR_FILENO);
	}
	int waitstatus;
	wait(&waitstatus);
	int code = WEXITSTATUS(waitstatus);
	close(out[0]);
	close(err[0]);
	return code;
	// }

	// return 0;
}
