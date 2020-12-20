#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>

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

	char *src_path = "/usr/local/bin/docker-explorer";
	char *dst_path = "/tmp/docker_env/usr/local/bin/docker-explorer";
	FILE* in_file = fopen(src_path, "rb");
	FILE* out_file = fopen(dst_path, "wb");
	size_t len = 0;
	char buffer[BUFSIZ] = {'\0'};

	while ((len = fread(buffer, BUFSIZ, 1, in_file)) > 0)
	{
		fwrite(buffer, BUFSIZ, 1, out_file);
	}
	fclose(in_file);
	fclose(out_file);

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
		printf("%s\n", command);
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
