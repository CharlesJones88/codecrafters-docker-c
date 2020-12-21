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

#ifndef __NR_pidfd_open
#define __NR_pidfd_open 434 /* System call # on most architectures */
#endif

static int
pidfd_open(pid_t pid, unsigned int flags)
{
	return syscall(__NR_pidfd_open, pid, flags);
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
	int code = 0;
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

	int child_pid = fork();
	if (child_pid == -1)
	{
		printf("Error forking!");
		return 1;
	}

	if (child_pid == 0)
	{
		// Replace current program with calling program
		int pid_fd = pidfd_open(child_pid, 0);
		setns(pid_fd, CLONE_NEWPID);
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
	}

	return 0;
}
