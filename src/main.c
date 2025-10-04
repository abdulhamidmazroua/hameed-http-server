#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>

	
#define HTTP_VERSION "HTTP/1.1"

#define OK_STATUS_CODE_NUMERIC "200"
#define OK_STATUS_CODE_STRING "OK"

#define NOT_FOUND_STATUS_CODE_NUMERIC "404"
#define NOT_FOUND_STATUS_CODE_STRING "NOT_FOUND"


char *defined_headers[] = {"Content-Type", "Content-Length", "User-Agent"};
int server_fd;

void* process_request(void *args);
void construct_http_response(char *response, int status_code, char *headers, char *body);
void cleanup(int fd);
void signal_handler(int signal);

int main() {
	// Disable output buffering
	setbuf(stdout, NULL);
 	setbuf(stderr, NULL);
	
	signal(SIGINT, signal_handler);
	signal(SIGTERM, signal_handler);

	printf("Logs from your program will appear here!\n");

	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1) {
		printf("Socket creation failed: %s...\n", strerror(errno));
		return 1;
	}
	
	int reuse = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
		printf("SO_REUSEADDR failed: %s \n", strerror(errno));
		return 1;
	}
	
	struct sockaddr_in serv_addr = { .sin_family = AF_INET ,
									 .sin_port = htons(4221),
									 .sin_addr = { htonl(INADDR_ANY) },
									};
	
	if (bind(server_fd, (struct sockaddr *) &serv_addr, sizeof(serv_addr)) != 0) {
		printf("Bind failed: %s \n", strerror(errno));
		return 1;
	}
	
	int connection_backlog = 5;
	if (listen(server_fd, connection_backlog) != 0) {
		printf("Listen failed: %s \n", strerror(errno));
		return 1;
	}
	
	printf("Waiting for a client to connect...\n");
	while (1) {
		pthread_t tid;
		pthread_create(&tid, NULL, process_request, NULL);
		pthread_detach(tid);
	}

	cleanup(server_fd);

	return 0;
}


void construct_http_response(char *response, int status_code, char* headers, char* body) {
	// Build proper HTTP response
	sprintf(response, "%s %s %s\r\n%s\r\n%s", 
		HTTP_VERSION,
		status_code == 200 ? OK_STATUS_CODE_NUMERIC : NOT_FOUND_STATUS_CODE_NUMERIC,
		status_code == 200 ? OK_STATUS_CODE_STRING : NOT_FOUND_STATUS_CODE_STRING,
		headers,
		body);
}

void *process_request(void *args) {
	
	socklen_t client_addr_len;
	struct sockaddr_in client_addr;
	client_addr_len = sizeof(client_addr);
	
	int client_fd = accept(server_fd, (struct sockaddr *) &client_addr, &client_addr_len);
	if (client_fd == -1) {
		perror("accpet client");
		return NULL;
	}
	printf("Client connected\n");

	

	char buf[8192] = {0};
	int n = recv(client_fd, buf, sizeof(buf), 0);
	if (n > 0) {
		buf[n] = '\0';
	}else if (n == -1) {
		perror("recv");
		cleanup(client_fd);
		return NULL;
	}else if (n == 0) {
		perror("connection closed before recv");
		cleanup(client_fd);
		return NULL;
	}
	
	// Parse HTTP request structure upfront using sscanf()
	char method[16], path[256], version[16];
	if (sscanf(buf, "%15s %255s %15s", method, path, version) != 3) {
		printf("Failed to parse HTTP request\n");
		cleanup(client_fd);
		return NULL;
	}
	
	printf("Parsed: Method=%s, Path=%s, Version=%s\n", method, path, version);
	
	char response[1024] = {0};
	char headers[256] = {0};
	char body[256] = {0};
	int status_code;
	
	// Clean routing logic using strcmp()
	if (strcmp(path, "/") == 0) {
		status_code = 200;
		
	} else if (strncmp(path, "/echo/", 6) == 0) {
		// Extract substring cleanly using pointer arithmetic
		if (strlen(path+6) >= 256) {
			fprintf(stderr, "Maximum characters allowed for a route is 256");
			cleanup(client_fd);
			return NULL;
		}
		strcpy(body, path + 6);  // Skip "/echo/" part
		
		// Build headers using sprintf()
		sprintf(headers, "Content-Type: text/plain\r\nContent-Length: %zu\r\n", strlen(body));
		status_code = 200;
		
	} else if (strcmp(path, "/user-agent") == 0) {
		// Extract User-Agent using strstr() + strncpy()
		char* ua_start = strstr(buf, "User-Agent: ");
		if (ua_start) {
			ua_start += 12;  // Skip "User-Agent: "
			char* ua_end = strstr(ua_start, "\r\n");
			if (ua_end) {
				size_t ua_len = ua_end - ua_start;
				strncpy(body, ua_start, ua_len);
				body[ua_len] = '\0';
			}
		}
		sprintf(headers, "Content-Type: text/plain\r\nContent-Length: %zu\r\n", strlen(body));
		status_code = 200;
		
	} else {
		status_code = 404;
	}
	
	printf("Headers: %s", headers);
	printf("Body: %s\n", body);

	construct_http_response(response, status_code, headers, body);

	if (send(client_fd, response, strlen(response), 0) <= 0) {
		perror("sending issue");
		cleanup(client_fd);
		return NULL;
	}
	
	printf("The following was sent to the client:\n%s", response);
	cleanup(client_fd);
	return NULL;
}
void cleanup(int fd) {
	printf("Closing the connections ..\n");
	close(fd);
	printf("Connections closed.\n\n");
}
void signal_handler(int signal) {
	printf("\nReceived signal %d, shutting down gracefully...\n", signal);
	if (server_fd > 0) {
		cleanup(server_fd);
	}
	exit(0);
}