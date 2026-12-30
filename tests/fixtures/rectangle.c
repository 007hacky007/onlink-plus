/* An invented program for the tests of the sealed container: it notes what it can
   reach, then draws one coloured rectangle, or ends with CRASH. */
#include <arpa/inet.h>
#include <SDL/SDL.h>
#include <SDL/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static void can_write(const char *path)
{
	FILE *file = fopen(path, "w");
	fprintf(stderr, "write %s: %s\n", path, file ? "yes" : "no");
	if (file)
		fclose(file);
}

int main(int argc, char **argv)
{
	char path[256];
	struct sockaddr_in there = {.sin_family = AF_INET, .sin_port = htons(53)};

	snprintf(path, sizeof(path), "%s/.uplink-reconnected", getenv("HOME"));
	mkdir(path, 0700);
	strcat(path, "/log");
	freopen(path, "w", stderr);
	setvbuf(stderr, NULL, _IONBF, 0);
	fprintf(stderr, "arguments: %d %s\nuser: %d\n", argc - 1, argv[1], getuid());
	fprintf(stderr, "data: %s\n", access("data.dat", R_OK) ? "no" : "yes");
	can_write("/game/new");
	can_write("/usr/new");
	inet_aton("1.1.1.1", &there.sin_addr);
	int made = socket(AF_INET, SOCK_STREAM, 0);
	int failed = connect(made, (struct sockaddr *)&there, sizeof(there));
	fprintf(stderr, "network: %s\n", failed ? "no" : "yes");
#ifdef CRASH
	fprintf(stderr, "about to stop\n");
	puts("last words");
	fflush(stdout);
	abort();
#endif
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) || !SDL_SetVideoMode(640, 480, 24, SDL_OPENGL)) {
		fprintf(stderr, "SDL: %s\n", SDL_GetError());
		return 1;
	}
	fprintf(stderr, "renderer: %s\n", (const char *)glGetString(GL_RENDERER));
	for (;;) { /* also when asked to stop */
		SDL_Event event;
		while (SDL_PollEvent(&event))
			;
		glClear(GL_COLOR_BUFFER_BIT);
		glColor3ub(200, 30, 90);
		glRectf(-0.5f, -0.5f, 0.5f, 0.5f);
		SDL_GL_SwapBuffers();
		SDL_Delay(50);
	}
}
