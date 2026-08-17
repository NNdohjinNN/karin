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

enum corinKey {
	ARROW_LEFT = 1000,
	ARROW_RIGHT,
	ARROW_UP,
	ARROW_DOWN,
	DEL_KEY,
	HOME_KEY,
	END_KEY,
	PAGE_UP,
	PAGE_DOWN
};

/* Data Stuff */

typedef struct editrow {
	int size;
	char *chars;
} editrow;

struct corinConfig {
	int cx, cy;
	int screenrows;
	int screencolumns;
	int numrows;
	editrow row;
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

int corinReadKey() {
	int nread;
	char c;
	while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
		if (nread == -1 && errno != EAGAIN) overcook("read");
	}
	if (c =='\x1b') {
		char seq[3];

		if (read(STDIN_FILENO, &seq[0], 1) !=1) return '\x1b';
		if (read(STDIN_FILENO, &seq[1], 1) !=1) return '\x1b';

		if (seq[0] =='[') {
			if (seq[1] >= '0' && seq[1] <= '9') {
				if (read(STDIN_FILENO, &seq[2], 1) != 1) return '\x1b';
				if (seq[2] == '~') {
					switch (seq[1]) {
							
							case '1': return HOME_KEY;
							case '3': return DEL_KEY;
							case '4': return END_KEY;
							case '5': return PAGE_UP;
							case '6': return PAGE_DOWN;
						  case '7': return HOME_KEY;
						  case '8': return END_KEY;
						}
		  }			  
		} else {
			switch (seq[1]) {
				case 'A': return ARROW_UP;
				case 'B': return ARROW_DOWN;
				case 'C': return ARROW_RIGHT;
				case 'D': return ARROW_LEFT;
				case 'H': return HOME_KEY;
				case 'F': return END_KEY;
			}
		}
	} else if (seq[0] == 'O') {
		switch (seq[1]) {
			case 'H': return HOME_KEY;
			case 'F': return END_KEY;
		}
	}

		return '\x1b';
  } else {
	return c;
  }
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
void corinCursorMotion(int key) {
	switch (key) {
		case ARROW_LEFT:
			if (E.cx != 0) {
				E.cx--;
			}
			break;
		case ARROW_DOWN:
			if (E.cx != E.screencolumns - 1) {
				E.cy++;
			}
			break;
		case ARROW_UP:
			if (E.cy != 0) {
				E.cy--;
			}
			break;
		case ARROW_RIGHT:
			if (E.cy != E.screenrows - 1) {
				E.cx++;
			}
			break;
	}
}

void corinProcessKeypress() {
	int c = corinReadKey();

	switch (c) {
		case CTRL_KEY('q'):
			write(STDOUT_FILENO, "\x1b[2J", 4);
			write(STDOUT_FILENO, "\x1b[H", 3);
			exit(0);
			break;

		case HOME_KEY:
			E.cx = 0;
			break;

		case END_KEY:
			E.cx = E.screencolumns - 1;
			break;

		case PAGE_UP:
		case PAGE_DOWN:
			{
				int times = E.screenrows;
				while (times--)
					corinCursorMotion(c == PAGE_UP ? ARROW_UP : ARROW_DOWN);
			}
			break;

		case ARROW_LEFT:
		case ARROW_DOWN:
		case ARROW_UP:
		case ARROW_RIGHT:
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
	E.numrows = 0;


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
