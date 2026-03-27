all : pseudo-shell
	
	
pseudo-shell: command.o string_parser.o
	gcc -g -o pseudo-shell command.o string_parser.o
	
	
command.o: command.c command.h
	gcc -g -c command.c
	
string_parser.o: string_parser.c string_parser.h
	gcc -g -c string_parser.c
	
clean:
	rm -f core *.o pseudo-shell output.txt
