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
#include <curl/curl.h>

#if !defined(CLONE_NEWPID)
#define CLONE_NEWPID 0x20000000
#endif

const char *AUTH_URL = "https://auth.docker.io/token";
const char *DOCKER_REGISTRY_URL = "registry.docker.io";
const char *DOCKER_HUB_REGISTRY_URL = "registry.hub.docker.com";

struct clone_args
{
	char *command;
	char **argv;
};

int out[2];
int err[2];

struct string
{
	char *ptr;
	size_t len;
};

void init_string(struct string *s)
{
	s->len = 0;
	s->ptr = malloc(s->len + 1);
	if (s->ptr == NULL)
	{
		fprintf(stderr, "malloc() failed\n");
		exit(EXIT_FAILURE);
	}
	s->ptr[0] = '\0';
}

size_t writefunc(void *ptr, size_t size, size_t nmemb, struct string *s)
{
	size_t new_len = s->len + size * nmemb;
	s->ptr = realloc(s->ptr, new_len + 1);
	if (s->ptr == NULL)
	{
		fprintf(stderr, "realloc() failed\n");
		exit(EXIT_FAILURE);
	}
	memcpy(s->ptr + s->len, ptr, size * nmemb);
	s->ptr[new_len] = '\0';
	s->len = new_len;

	return size * nmemb;
}

char *get_token(char *img)
{
	CURL *curl = curl_easy_init();
	CURLcode res;
	if (curl)
	{
		struct string s;
		init_string(&s);
		char buffer[BUFSIZ];
		sprintf(buffer, "%s?service=%s&scope=repository:library/%s:pull,push", AUTH_URL, DOCKER_REGISTRY_URL, img);
		curl_easy_setopt(curl, CURLOPT_URL, buffer);
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writefunc);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &s);

		res = curl_easy_perform(curl);

		if (res != CURLE_OK)
		{
			fprintf(stderr, "curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
		}

		return s.ptr;
	}
}

void get_manifest(struct string *data, struct string *resp_headers, char *token, char *img, char *digest)
{
	CURL *curl = curl_easy_init();
	CURLcode res;

	struct string body = *data;
	struct string temp_headers = *resp_headers;

	if (curl)
	{
		struct curl_slist *headers = NULL;
		headers = curl_slist_append(headers, token);

		char manifest[BUFSIZ];
		sprintf(manifest, "https://%s/v2/library/%s/manifests/latest", DOCKER_HUB_REGISTRY_URL, img);
		curl_easy_setopt(curl, CURLOPT_URL, manifest);
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writefunc);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
		curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, writefunc);
		curl_easy_setopt(curl, CURLOPT_HEADERDATA, &temp_headers);

		res = curl_easy_perform(curl);

		if (res != CURLE_OK)
		{
			fprintf(stderr, "curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
		}
		char *header = strtok(temp_headers.ptr, "\n");
		while (header != NULL)
		{
			if (strstr(header, "Docker-Content-Digest") != NULL)
			{
				int count = strlen("Docker-Content-Digest: ");
				memcpy(digest, &header[count], strlen(header) - count - 1);
				digest[strlen(header) - count] = '\0';
				break;
			}
			header = strtok(NULL, "\n");
		}
	}
	printf("%s\n", body);
	*data = body;
	*resp_headers = temp_headers;
}

size_t write_data(void *ptr, size_t size, size_t nmemb, FILE *stream)
{
	return fwrite(ptr, size, nmemb, stream);
}

void pull_layer(char *token, char *img, char *digest)
{
	CURL *curl = curl_easy_init();
	CURLcode res;

	if (curl)
	{
		char file_path[FILENAME_MAX];
		sprintf(file_path, "library/%s", img);
		FILE *fp = fopen(file_path, "wb");

		struct curl_slist *headers = NULL;
		headers = curl_slist_append(headers, token);

		char layer_url[BUFSIZ];
		sprintf(layer_url, "https://%s/v2/library/%s/blobs/%s", DOCKER_HUB_REGISTRY_URL, img, digest);
		curl_easy_setopt(curl, CURLOPT_URL, layer_url);
		curl_easy_setopt(curl, CURLOPT_VERBOSE, 1);
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_data);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
		printf("making request");
		res = curl_easy_perform(curl);
		printf("endpoint called\n");

		if (res != CURLE_OK)
		{
			fprintf(stderr, "curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
		}
		fclose(fp);
		system("ls");
		printf("file written");
	}
}

int worker(void *arg)
{
	struct clone_args *args = (struct clone_args *)arg;
	close(out[0]);
	close(err[0]);
	dup2(out[1], STDOUT_FILENO);
	dup2(err[1], STDERR_FILENO);
	char *img = args->argv[2];

	char *response = get_token(img);

	char *data = strtok(response, ",");
	char token_buff[4096];
	memcpy(token_buff, &response[10], 4096);
	token_buff[strlen(token_buff) - 1] = '\0';
	char token[2048];
	sprintf(token, "Authorization: Bearer %s", token_buff);

	free(response);
	struct string s;
	struct string resp_headers;
	init_string(&s);
	init_string(&resp_headers);
	char digest[BUFSIZ];

	get_manifest(&s, &resp_headers, token, img, &digest[0]);

	pull_layer(token, img, digest);

	free(s.ptr);
	free(resp_headers.ptr);
	execv(args->command, &args->argv[3]);
	close(out[1]);
	close(err[1]);
	return 0;
}

// Usage: your_docker.sh run <image> <command> <arg1> <arg2> ...
int main(int argc, char *argv[])
{
	curl_global_init(CURL_GLOBAL_DEFAULT);

system("which jq\n");
system("is it here?\n");
	// Disable output buffering
	setbuf(stdout, NULL);

	// Uncomment this block to pass the first stage
	char *command = argv[3];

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
		if (mkdir("/tmp/docker_env/etc", 0777) != 0)
		{
			perror("mkdir");
			return 1;
		}
		if (mkdir("/tmp/docker_env/etc/ssl", 0777) != 0)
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
		system("cp -R /etc/ssl/ /tmp/docker_env/etc/");
	}

	system("cp /usr/local/bin/docker-explorer /tmp/docker_env/usr/local/bin/");
	system("cp /etc/resolv.conf /tmp/docker_env/etc/");

	chdir("/tmp/docker_env");
	if (chroot("/tmp/docker_env") != 0)
	{
		perror("chroot /tmp/docker_env");
		return 1;
	}

	pipe(out);
	pipe(err);

	char stack[8192];
	struct clone_args args;
	args.command = command;
	args.argv = argv;
	int child_pid = clone(worker, stack + sizeof(stack), CLONE_NEWPID, (void *)&args);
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
	curl_global_cleanup();
	return code;
	// }

	// return 0;
}
