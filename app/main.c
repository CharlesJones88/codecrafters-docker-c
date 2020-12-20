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
	char *dst_path = "/tmp/docker_env/usr/local/bin";

	FILE *src_file, *dst_file;

	src_file = fopen(src_path, "rb");
	dst_file = fopen(dst_path, "wb");

	size_t n, m;
	unsigned char buff[8192];
	do {
		n = fread(buff, 1, sizeof buff, src_file);
		if (n) m = fwrite(buff, 1, n, dst_file);
		else m = 0;
	} while ((n > 0) && (n == m));

	fclose(src_file);
	fclose(dst_file);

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
