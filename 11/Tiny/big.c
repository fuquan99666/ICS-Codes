/*
 * big.c - A concurrent HTTP/1.1 server with static, CGI, and proxy support.
 */
#include "csapp.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>

#define BIG_BUFSIZE 8192
#define BIG_MAX_HEADERS (16 * MAXLINE)
#define BIG_CACHE_ENTRIES 12
#define BIG_CACHE_KEY 2048
#define BIG_CACHE_HEADER (8 * MAXLINE)
#define BIG_CACHE_BODY (1024 * 1024)

typedef struct {
	int valid;
	size_t body_len;
	unsigned long stamp;
	time_t expires;
	char key[BIG_CACHE_KEY];
	char header[BIG_CACHE_HEADER];
	unsigned char body[BIG_CACHE_BODY];
} cache_entry_t;

typedef struct {
	sem_t mutex;
	unsigned long clock;
	cache_entry_t entries[BIG_CACHE_ENTRIES];
} proxy_cache_t;

static proxy_cache_t *proxy_cache;

void doit(int fd);
int read_requesthdrs(rio_t *rp, char *headers, size_t headers_size,
					 int *request_close, int *cache_bypass);
int parse_uri(char *uri, char *filename, char *cgiargs);
void serve_static(int fd, char *filename, int filesize, int keep_alive);
void get_filetype(char *filename, char *filetype);
void serve_dynamic(int fd, char *filename, char *cgiargs, int keep_alive);
int serve_proxy(int fd, char *uri, char *headers, int keep_alive,
				int cache_bypass);
void clienterror(int fd, char *cause, char *errnum,
				 char *shortmsg, char *longmsg);
void sigchld_handler(int sig);

int main(int argc, char **argv)
{
	int listenfd, connfd;
	char hostname[MAXLINE], port[MAXLINE];
	socklen_t clientlen;
	struct sockaddr_storage clientaddr;

	if (argc != 2) {
		fprintf(stderr, "usage: %s <port>\n", argv[0]);
		exit(1);
	}

	Signal(SIGCHLD, sigchld_handler);
	Signal(SIGPIPE, SIG_IGN);
	proxy_cache = mmap(NULL, sizeof(*proxy_cache), PROT_READ | PROT_WRITE,
					   MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (proxy_cache == MAP_FAILED) {
		unix_error("mmap proxy cache error");
	}
	memset(proxy_cache, 0, sizeof(*proxy_cache));
	Sem_init(&proxy_cache->mutex, 1, 1);
	listenfd = Open_listenfd(argv[1]);
	while (1) {
		clientlen = sizeof(clientaddr);
		connfd = Accept(listenfd, (SA *)&clientaddr, &clientlen);
		Getnameinfo((SA *)&clientaddr, clientlen, hostname, MAXLINE,
					port, MAXLINE, 0);
		printf("Accepted connection from (%s, %s)\n", hostname, port);

		if (Fork() == 0) {
			/* CGI children are waited for synchronously in this process. */
			Signal(SIGCHLD, SIG_DFL);
			Close(listenfd);
			doit(connfd);
			Close(connfd);
			exit(0);
		}
		Close(connfd);
	}
}

/*
 * doit - handle one HTTP request/response transaction
 */
void doit(int fd)
{
	rio_t rio;

	Rio_readinitb(&rio, fd);
	while (1) {
		int is_static, request_close, cache_bypass;
		struct stat sbuf;
		char buf[MAXLINE], method[MAXLINE], uri[MAXLINE], version[MAXLINE];
		char filename[MAXLINE], cgiargs[MAXLINE], headers[BIG_MAX_HEADERS];
		int n;

		if (Rio_readlineb(&rio, buf, MAXLINE) <= 0)
			return;
		if (sscanf(buf, "%15s %4095s %15s", method, uri, version) != 3) {
			clienterror(fd, "request", "400", "Bad Request",
						"HTTP request line could not be parsed");
			return;
		}
		n = read_requesthdrs(&rio, headers, sizeof(headers),
						 &request_close, &cache_bypass);
		if (n < 0) {
			clienterror(fd, "headers", "431", "Request Header Fields Too Large",
						"Request headers are too large");
			return;
		}
		if (!strcasecmp(version, "HTTP/1.1")) {
			/* HTTP/1.1 is persistent unless the client explicitly closes. */
		} else {
			request_close = request_close || !strcasestr(headers, "keep-alive");
		}

		if (strcasecmp(method, "GET")) {
			clienterror(fd, method, "501", "Not Implemented",
						"Big supports GET requests only");
			return;
		}

		/* Absolute-form URLs are handled as HTTP proxy requests. */
		if (!strncasecmp(uri, "http://", 7)) {
			if (!serve_proxy(fd, uri, headers, !request_close, cache_bypass))
				return;
			continue;
		}

		is_static = parse_uri(uri, filename, cgiargs);
		if (is_static < 0) {
			clienterror(fd, uri, "400", "Bad Request", "Invalid URI");
			return;
		}
		if (stat(filename, &sbuf) < 0) {
			clienterror(fd, filename, "404", "Not found",
						"Tiny could not find this file");
			return;
		}

		if (!S_ISREG(sbuf.st_mode) ||
			(is_static && !(S_IRUSR & sbuf.st_mode)) ||
			(!is_static && !(S_IXUSR & sbuf.st_mode))) {
			clienterror(fd, filename, "403", "Forbidden",
						is_static ? "Tiny could not read this file" :
						"Tiny could not run the CGI program");
			return;
		}
		if (is_static)
				serve_static(fd, filename, (int)sbuf.st_size, !request_close);
		else {
			serve_dynamic(fd, filename, cgiargs, 0);
			return;
		}

		if (request_close)
			return;
	}
}

/*
 * read_requesthdrs - consume HTTP request headers
 */
int read_requesthdrs(rio_t *rp, char *headers, size_t headers_size,
					 int *request_close, int *cache_bypass)
{
	char buf[MAXLINE];
	size_t used = 0;

	*request_close = 0;
	*cache_bypass = 0;
	headers[0] = '\0';
	while (Rio_readlineb(rp, buf, MAXLINE) > 0 && strcmp(buf, "\r\n")) {
		size_t len = strlen(buf);
		if (used + len >= headers_size)
			return -1;
		memcpy(headers + used, buf, len + 1);
		used += len;
		if (!strncasecmp(buf, "Connection:", 11) &&
			strcasestr(buf, "close"))
			*request_close = 1;
		if (!strncasecmp(buf, "Cache-Control:", 14) &&
			(strcasestr(buf, "no-cache") || strcasestr(buf, "no-store")))
			*cache_bypass = 1;
		if (!strncasecmp(buf, "Pragma:", 7) && strcasestr(buf, "no-cache"))
			*cache_bypass = 1;
		if (!strncasecmp(buf, "Authorization:", 14) ||
			!strncasecmp(buf, "Cookie:", 7) ||
			!strncasecmp(buf, "Range:", 6) ||
			!strncasecmp(buf, "If-None-Match:", 14) ||
			!strncasecmp(buf, "If-Modified-Since:", 18))
			*cache_bypass = 1;
	}
	return (int)used;
}

/*
 * parse_uri - map an origin-form URI to a local path and CGI arguments
 *             return 0 for CGI, 1 for static content, and -1 for invalid URI
 */
int parse_uri(char *uri, char *filename, char *cgiargs)
{
	char *ptr;

	if (!strstr(uri, "cgi-bin")) { /* Static content */
		strcpy(cgiargs, "");
		strcpy(filename, ".");
		strcat(filename, uri);
		if (uri[strlen(uri) - 1] == '/')
			strcat(filename, "home.html");
		return 1;
	} else { /* Dynamic content */
		ptr = index(uri, '?');
		if (ptr) {
			strcpy(cgiargs, ptr + 1);
			*ptr = '\0';
		} else {
			strcpy(cgiargs, "");
		}
		strcpy(filename, ".");
		strcat(filename, uri);
		return 0;
	}
}

/*
 * serve_static - copy a file back to the client
 */
void serve_static(int fd, char *filename, int filesize, int keep_alive)
{
	int srcfd;
	char *srcp, filetype[64], buf[MAXLINE];
	char *connection = keep_alive ? "keep-alive" : "close";

	get_filetype(filename, filetype);
	snprintf(buf, sizeof(buf),
			 "HTTP/1.1 200 OK\r\nServer: Big Web Server\r\n"
			 "Content-Length: %d\r\nContent-Type: %s\r\n"
			 "Connection: %s\r\n\r\n", filesize, filetype, connection);
	Rio_writen(fd, buf, strlen(buf));
	if (filesize == 0)
		return;

	srcfd = Open(filename, O_RDONLY, 0);
	srcp = Mmap(0, filesize, PROT_READ, MAP_PRIVATE, srcfd, 0);
	Close(srcfd);
	Rio_writen(fd, srcp, filesize);
	Munmap(srcp, filesize);
}

/*
 * get_filetype - derive file type from file name
 */
void get_filetype(char *filename, char *filetype)
{
	char *dot = strrchr(filename, '.');

	if (dot && !strcasecmp(dot, ".html"))
		strcpy(filetype, "text/html; charset=utf-8");
	else if (dot && !strcasecmp(dot, ".gif"))
		strcpy(filetype, "image/gif");
	else if (dot && !strcasecmp(dot, ".png"))
		strcpy(filetype, "image/png");
	else if (dot && (!strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg")))
		strcpy(filetype, "image/jpeg");
	else if (dot && !strcasecmp(dot, ".css"))
		strcpy(filetype, "text/css; charset=utf-8");
	else if (dot && !strcasecmp(dot, ".js"))
		strcpy(filetype, "application/javascript");
	else
		strcpy(filetype, "text/plain; charset=utf-8");
}

/*
 * serve_dynamic - run a CGI program on behalf of the client
 */
void serve_dynamic(int fd, char *filename, char *cgiargs, int keep_alive)
{
	char buf[MAXLINE], *emptylist[] = { NULL };

	snprintf(buf, sizeof(buf), "HTTP/1.1 200 OK\r\n");
	Rio_writen(fd, buf, strlen(buf));
	snprintf(buf, sizeof(buf), "Server: Big Web Server\r\nConnection: %s\r\n",
			 keep_alive ? "keep-alive" : "close");
	Rio_writen(fd, buf, strlen(buf));

	if (Fork() == 0) {
		setenv("QUERY_STRING", cgiargs, 1);
		Dup2(fd, STDOUT_FILENO);
		Execve(filename, emptylist, environ);
	}
	Wait(NULL);
}

/*
 * serve_proxy - forward one HTTP GET request to the requested web server
 */
static int proxy_cache_get(const char *key, char **headerp, char **bodyp,
					   size_t *body_lenp)
{
	int i, found = 0;
	time_t now = time(NULL);

	P(&proxy_cache->mutex);
	for (i = 0; i < BIG_CACHE_ENTRIES; i++) {
		cache_entry_t *entry = &proxy_cache->entries[i];
		if (!entry->valid || entry->expires <= now || strcmp(entry->key, key))
			continue;
		*headerp = strdup(entry->header);
		*bodyp = malloc(entry->body_len ? entry->body_len : 1);
		if (*headerp && *bodyp) {
			memcpy(*bodyp, entry->body, entry->body_len);
			*body_lenp = entry->body_len;
			entry->stamp = ++proxy_cache->clock;
			found = 1;
		} else {
			free(*headerp);
			free(*bodyp);
			*headerp = NULL;
			*bodyp = NULL;
		}
		break;
	}
	V(&proxy_cache->mutex);
	return found;
}

static void proxy_cache_put(const char *key, const char *header,
						const unsigned char *body, size_t body_len)
{
	int i, victim = 0;
	unsigned long oldest = ULONG_MAX;
	time_t now = time(NULL);

	if (strlen(key) >= BIG_CACHE_KEY || strlen(header) >= BIG_CACHE_HEADER ||
		body_len > BIG_CACHE_BODY)
		return;
	P(&proxy_cache->mutex);
	for (i = 0; i < BIG_CACHE_ENTRIES; i++) {
		cache_entry_t *entry = &proxy_cache->entries[i];
		if (entry->valid && !strcmp(entry->key, key)) {
			victim = i;
			oldest = 0;
			break;
		}
		if (!entry->valid || entry->expires <= now) {
			victim = i;
			oldest = 0;
			break;
		}
		if (entry->stamp < oldest) {
			oldest = entry->stamp;
			victim = i;
		}
	}
	{
		cache_entry_t *entry = &proxy_cache->entries[victim];
		entry->valid = 0;
		strcpy(entry->key, key);
		strcpy(entry->header, header);
		memcpy(entry->body, body, body_len);
		entry->body_len = body_len;
		entry->expires = now + 60;
		entry->stamp = ++proxy_cache->clock;
		entry->valid = 1;
	}
	V(&proxy_cache->mutex);
}

/*
 * serve_proxy - forward one HTTP GET request and cache small, complete 200s
 */
int serve_proxy(int fd, char *uri, char *headers, int keep_alive,
				int cache_bypass)
{
	char *authority, *path, *portptr, *end;
	char hostname[MAXLINE], port[MAXLINE], target[MAXLINE], key[BIG_CACHE_KEY];
	char upstream_req[BIG_MAX_HEADERS], buf[BIG_BUFSIZE];
	char response_header[BIG_CACHE_HEADER], status_line[MAXLINE];
	char response_version[MAXLINE], reason[MAXLINE], header_line[MAXLINE];
	int clientfd, n, status = 0, has_length = 0, chunked = 0;
	int cacheable = 0, downstream_keep;
	long portnum = 80, content_length = -1;
	size_t header_used = 0, body_read = 0;
	unsigned char *cached_body = NULL;
	rio_t server_rio;

	authority = uri + 7;
	path = strpbrk(authority, "/?");
	if (path) {
		if (*path == '?') {
			if (snprintf(target, sizeof(target), "/%s", path) >= (int)sizeof(target)) {
				clienterror(fd, uri, "414", "URI Too Long", "Proxy request target is too long");
				return 0;
			}
			*path = '\0';
		} else {
			if (strlen(path) >= sizeof(target)) {
				clienterror(fd, uri, "414", "URI Too Long", "Proxy request target is too long");
				return 0;
			}
			strcpy(target, path);
			*path = '\0';
		}
	} else {
		strcpy(target, "/");
	}
	portptr = strrchr(authority, ':');
	if (portptr) {
		*portptr++ = '\0';
		errno = 0;
		portnum = strtol(portptr, &end, 10);
		if (errno || *portptr == '\0' || *end != '\0' ||
			portnum < 1 || portnum > 65535) {
			clienterror(fd, uri, "400", "Bad Request", "Invalid proxy port");
			return 0;
		}
	}
	if (strlen(authority) == 0 || strlen(authority) >= sizeof(hostname)) {
		clienterror(fd, uri, "400", "Bad Request", "Invalid proxy host");
		return 0;
	}
	snprintf(hostname, sizeof(hostname), "%s", authority);
	snprintf(port, sizeof(port), "%ld", portnum);
	if (snprintf(key, sizeof(key), "%s://%s:%s%s", "http", hostname, port, target)
		>= (int)sizeof(key)) {
		clienterror(fd, uri, "414", "URI Too Long", "Proxy cache key is too long");
		return 0;
	}

	if (!cache_bypass) {
		char *cache_header = NULL, *cache_body = NULL;
		char hit_header[BIG_CACHE_HEADER];
		size_t cache_body_len = 0;
		if (proxy_cache_get(key, &cache_header, &cache_body, &cache_body_len)) {
			char *saveptr, *line = strtok_r(cache_header, "\r\n", &saveptr);
			size_t used = 0;
			while (line) {
				if (strncasecmp(line, "Connection:", 11) &&
					strncasecmp(line, "X-Proxy-Cache:", 14)) {
					n = snprintf(hit_header + used, sizeof(hit_header) - used,
							 "%s\r\n", line);
					if (n < 0 || (size_t)n >= sizeof(hit_header) - used)
						break;
					used += (size_t)n;
				}
				line = strtok_r(NULL, "\r\n", &saveptr);
			}
			n = snprintf(hit_header + used, sizeof(hit_header) - used,
					 "X-Proxy-Cache: HIT\r\nConnection: %s\r\n\r\n",
					 keep_alive ? "keep-alive" : "close");
			if (n > 0 && (size_t)n < sizeof(hit_header) - used)
				Rio_writen(fd, hit_header, used + (size_t)n);
			Rio_writen(fd, cache_body, cache_body_len);
			free(cache_header);
			free(cache_body);
			return keep_alive;
		}
	}

	clientfd = Open_clientfd(hostname, port);
	if (clientfd < 0) {
		clienterror(fd, hostname, "502", "Bad Gateway", "Could not connect to destination");
		return 0;
	}
	n = snprintf(upstream_req, sizeof(upstream_req),
				 "GET %s HTTP/1.0\r\nHost: %s%s%s\r\nConnection: close\r\n",
				 target, hostname, portnum == 80 ? "" : ":", portnum == 80 ? "" : port);
	if (n < 0 || (size_t)n >= sizeof(upstream_req)) {
		Close(clientfd);
		clienterror(fd, uri, "414", "URI Too Long", "Proxy request is too long");
		return 0;
	}
	{
		char *saveptr, *line = strtok_r(headers, "\n", &saveptr);
		while (line) {
			size_t len = strlen(line);
			if (len && line[len - 1] == '\r')
				line[--len] = '\0';
			if (*line && strncasecmp(line, "Host:", 5) &&
				strncasecmp(line, "Connection:", 11) &&
				strncasecmp(line, "Proxy-Connection:", 17) &&
				strncasecmp(line, "User-Agent:", 11) &&
				strncasecmp(line, "Accept-Encoding:", 16)) {
				int written = snprintf(upstream_req + n, sizeof(upstream_req) - (size_t)n,
								"%s\r\n", line);
				if (written < 0 || (size_t)written >= sizeof(upstream_req) - (size_t)n) {
					Close(clientfd);
					clienterror(fd, uri, "431", "Request Header Fields Too Large",
								"Proxy request headers are too large");
					return 0;
				}
				n += written;
			}
			line = strtok_r(NULL, "\n", &saveptr);
		}
	}
	{
		int written = snprintf(upstream_req + n, sizeof(upstream_req) - (size_t)n,
						   "Accept-Encoding: identity\r\n\r\n");
		if (written < 0 || (size_t)written >= sizeof(upstream_req) - (size_t)n) {
			Close(clientfd);
			clienterror(fd, uri, "431", "Request Header Fields Too Large",
						"Proxy request headers are too large");
			return 0;
		}
		n += written;
	}
	Rio_writen(clientfd, upstream_req, (size_t)n);
	Rio_readinitb(&server_rio, clientfd);
	if (Rio_readlineb(&server_rio, status_line, sizeof(status_line)) <= 0) {
		Close(clientfd);
		clienterror(fd, hostname, "502", "Bad Gateway", "Empty response from destination");
		return 0;
	}
	if (sscanf(status_line, "%15s %d %127[^\r\n]", response_version,
			   &status, reason) != 3) {
		Close(clientfd);
		clienterror(fd, hostname, "502", "Bad Gateway", "Invalid response from destination");
		return 0;
	}
	header_used = (size_t)snprintf(response_header, sizeof(response_header),
							   "HTTP/1.1 %d %s\r\n", status, reason);
	if (header_used >= sizeof(response_header)) {
		Close(clientfd);
		return 0;
	}
	while (Rio_readlineb(&server_rio, header_line, sizeof(header_line)) > 0 &&
		   strcmp(header_line, "\r\n")) {
		if (!strncasecmp(header_line, "Content-Length:", 15)) {
			char *value = header_line + 15, *number_end;
			while (*value == ' ' || *value == '\t') value++;
			errno = 0;
			content_length = strtol(value, &number_end, 10);
			while (*number_end == ' ' || *number_end == '\t' ||
				   *number_end == '\r' || *number_end == '\n') number_end++;
			has_length = !errno && number_end != value && *number_end == '\0' &&
				content_length >= 0;
		}
		if (!strncasecmp(header_line, "Transfer-Encoding:", 18) &&
			strcasestr(header_line, "chunked"))
			chunked = 1;
		if (!strncasecmp(header_line, "Set-Cookie:", 11) ||
			(!strncasecmp(header_line, "Cache-Control:", 14) &&
			 (strcasestr(header_line, "no-store") || strcasestr(header_line, "no-cache") ||
			  strcasestr(header_line, "private"))) ||
			!strncasecmp(header_line, "Vary:", 5))
			cache_bypass = 1;
		if (!strncasecmp(header_line, "Connection:", 11) ||
			!strncasecmp(header_line, "Keep-Alive:", 11) ||
			!strncasecmp(header_line, "Proxy-Connection:", 17))
			continue;
		{
			size_t len = strlen(header_line);
			if (header_used + len >= sizeof(response_header)) {
				Close(clientfd);
				clienterror(fd, uri, "502", "Bad Gateway", "Response headers too large");
				return 0;
			}
			memcpy(response_header + header_used, header_line, len);
			header_used += len;
			response_header[header_used] = '\0';
		}
	}
	if (has_length && !chunked) {
		n = snprintf(response_header + header_used, sizeof(response_header) - header_used,
				 "Connection: %s\r\n", keep_alive ? "keep-alive" : "close");
		downstream_keep = keep_alive;
	} else {
		n = snprintf(response_header + header_used, sizeof(response_header) - header_used,
				 "Connection: close\r\n");
		downstream_keep = 0;
	}
	if (n < 0 || (size_t)n >= sizeof(response_header) - header_used) {
		Close(clientfd);
		return 0;
	}
	header_used += (size_t)n;
	if (status == 200 && has_length && !chunked && content_length <= BIG_CACHE_BODY &&
		!cache_bypass)
		cacheable = 1;
	if (cacheable) {
		n = snprintf(response_header + header_used, sizeof(response_header) - header_used,
						 "X-Proxy-Cache: MISS\r\n\r\n");
		if (n < 0 || (size_t)n >= sizeof(response_header) - header_used)
			cacheable = 0;
		else
			header_used += (size_t)n;
	}
	if (!cacheable) {
		n = snprintf(response_header + header_used,
						 sizeof(response_header) - header_used, "\r\n");
		if (n < 0 || (size_t)n >= sizeof(response_header) - header_used) {
			Close(clientfd);
			return 0;
		}
		header_used += (size_t)n;
	}
	Rio_writen(fd, response_header, header_used);
	if (cacheable) {
		cached_body = malloc((size_t)content_length ? (size_t)content_length : 1);
		if (!cached_body)
			cacheable = 0;
	}
	while (has_length && body_read < (size_t)content_length) {
		size_t want = (size_t)content_length - body_read;
		if (want > sizeof(buf)) want = sizeof(buf);
		n = (int)Rio_readnb(&server_rio, buf, want);
		if (n <= 0)
			break;
		Rio_writen(fd, buf, (size_t)n);
		if (cacheable)
			memcpy(cached_body + body_read, buf, (size_t)n);
		body_read += (size_t)n;
	}
	if (!has_length || chunked) {
		while ((n = (int)Rio_readnb(&server_rio, buf, sizeof(buf))) > 0)
			Rio_writen(fd, buf, (size_t)n);
	}
	Close(clientfd);
	if (cacheable && body_read == (size_t)content_length)
		proxy_cache_put(key, response_header, cached_body, body_read);
	free(cached_body);
	return downstream_keep;
}

/*
 * clienterror - return an error message to the client
 */
void clienterror(int fd, char *cause, char *errnum,
				 char *shortmsg, char *longmsg)
{
	char buf[MAXLINE];
	int n;

	n = snprintf(buf, sizeof(buf),
				 "HTTP/1.1 %s %s\r\nContent-Type: text/plain; charset=utf-8\r\n"
				 "Connection: close\r\n\r\n%s: %s\n%s: %s\n",
				 errnum, shortmsg, errnum, shortmsg, longmsg, cause);
	if (n >= (int)sizeof(buf))
		n = sizeof(buf) - 1;
	Rio_writen(fd, buf, n);
}

/*
 * sigchld_handler - reap terminated connection children
 */
void sigchld_handler(int sig)
{
	int olderrno = errno;

	(void)sig;
	while (waitpid(-1, NULL, WNOHANG) > 0)
		;
	errno = olderrno;
}
