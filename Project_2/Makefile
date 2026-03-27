all : cpubound iobound part1 part2 part3 part4


cpubound:
	gcc -o cpubound cpubound.c

iobound:
	gcc -o iobound iobound.c

part1: part1.o string_parser.o
	gcc -o part1 part1.o string_parser.o
	
part1.o: part1.c
	gcc -c part1.c

part2: part2.o string_parser.o
	gcc -o part2 part2.o string_parser.o
	
part2.o: part2.c
	gcc -c part2.c

part3: part3.o string_parser.o
	gcc -o part3 part3.o string_parser.o
	
part3.o: part3.c
	gcc -c part3.c
	
part4: part4.o string_parser.o
	gcc -o part4 part4.o string_parser.o
	
part4.o: part4.c
	gcc -c part4.c
	
string_parser.o: string_parser.c string_parser.h
	gcc -c string_parser.c
	
clean:
	rm -f core *.o part1 part2 part3 part4 part5 iobound cpubound
