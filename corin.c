/* Included Headers */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <string.h>

/* Marcos */

#define CTRL_KEY(k) ((k) & 0x1f)
#define CORIN_VERSION "0.0.1"

/* Data Stuff */

struct corinConfig {
	int cx, cy;
	int screenrows;
	int screencolumns;
	struct termios cooked;
};

struct corinConfig E;

/* Set Terminal Things */

void overcook(const char *s) {
	write(STDOUT_FILENO, "\x1b[2J", 4);
	write(STDOUT_FILENO, "\x1b[H", 3);

	perror(s);
	exit(1);
}

void disableRaw() {
if	(tcsetattr(STDIN_FILENO, TCSAFLUSH, &E.cooked) == -1)
	overcook("tcsetattr");
}

void enableRaw() {

	if (tcgetattr(STDIN_FILENO, &E.cooked) == -1) overcook("tcgetattr");
	atexit(disableRaw);

	struct termios raw = E.cooked;
	raw.c_iflag &= ~(BRKINT | INPCK | ISTRIP | ICRNL | IXON);
	raw.c_oflag &= ~(OPOST);
	raw.c_cflag |= (CS8);
	raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
	raw.c_cc[VMIN] = 0;
	raw.c_cc[VTIME] = 1;
	
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}

char corinReadKey() {
	int nread;
	char c;
	while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
		if (nread == -1 && errno != EAGAIN) overcook("read");
	}
	return c;
}
int getCursorPosition(int *rows, int *cols) {
	char buf[32];
	unsigned int i = 0;
	
	if (write(STDOUT_FILENO,"\x1b[6n", 4) != 4) return -1;

	while (i < sizeof(buf) - 1)  {
		if (read(STDIN_FILENO, &buf[i], 1) != 1) break;
		if (buf[i] == 'R') break;
		i++;
	}
	buf[i] = '\0';
	
	if (buf[0] != '\x1b' || buf [1] != '[') return -1;
	if (sscanf(&buf[2], "%d;%d", rows, cols) != 2) return -1;

	return 0;
}


int getWindowSize(int *rows, int *cols) {
	struct winsize ws;
	
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
		if (write(STDOUT_FILENO, "\x1b[999C\x1b[999B", 12) != 12) return -1;
		return getCursorPosition(rows, cols);
	} else {
		*cols = ws.ws_col;
		*rows = ws.ws_row;
		return 0;
	}
}

/* Text Buffer */

struct abuf {
	char *b;
	int len;
};

#define ABUF_INIT {NULL, 0}

void abufAppend(struct abuf *ab, const char *s, int len) {
	char *new = realloc(ab->b, ab->len + len);

	if (new == NULL) return;
	memcpy(&new[ab->len], s, len);
	ab->b = new;
	ab->len += len;
}

void abufFree(struct abuf *ab) {
	free(ab->b);
}

/* Input */
void corinCursorMotion(char key) {
	switch (key) {
		case 'h':
			E.cx--;
			break;
		case 'j':
			E.cy++;
			break;
		case 'k':
			E.cy--;
			break;
		case 'l':
			E.cx++;
			break;
	}
}

void corinProcessKeypress() {
	char c = corinReadKey();

	switch (c) {
		case CTRL_KEY('q'):
			write(STDOUT_FILENO, "\x1b[2J", 4);
			write(STDOUT_FILENO, "\x1b[H", 3);
			exit(0);
			break;

		case 'h':
		case 'j':
		case 'k':
		case 'l':
			corinCursorMotion(c);
			break;
		}
}

/* Output */
void corinRows(struct abuf *ab) {
	int y;
	for (y = 0; y < E.screenrows; y++) {
		if (y == E.screenrows / 3) {
			char welcome[80];
			int welcomelen = snprintf(welcome, sizeof(welcome), "Corin Text Editor -- Version %s", CORIN_VERSION);
			if (welcomelen > E.screencolumns) welcomelen = E.screencolumns;
			int padding = (E.screencolumns - welcomelen) / 2;
			if (padding) {
				abufAppend(ab, "~", 1);
				padding--;
			}
			while (padding--) abufAppend(ab, " ", 1);
			abufAppend(ab, welcome, welcomelen);
		} else {
			abufAppend(ab, "~", 1);
		}

		abufAppend(ab, "\x1b[K", 3);
		if (y < E.screenrows - 1) {
			abufAppend(ab, "\r\n", 2);
		}
	}
}

void corinScreenClear() {
	struct abuf ab = ABUF_INIT;

	abufAppend(&ab, "\x1b[?25l", 6);
	abufAppend(&ab, "\x1b[H", 3);

	corinRows(&ab);

	char buf[32];
	snprintf(buf, sizeof(buf), "\x1b[%d;%dH", E.cy + 1, E.cx + 1);
	abufAppend(&ab, buf, strlen(buf));

	
	abufAppend(&ab, "\x1b[?25h", 6);


	write(STDOUT_FILENO, ab.b, ab.len);
	abufFree(&ab);
}

/* Init */

void initCorin() {
	E.cx = 0;
	E.cy = 0;


	if (getWindowSize(&E.screenrows, &E.screencolumns) == -1) overcook("getWindowSize");
}

int main() {
	enableRaw();
	initCorin();

	while(1) {
		corinScreenClear();
		corinProcessKeypress();
	}

	return 0;
}
