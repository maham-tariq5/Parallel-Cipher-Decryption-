all: encrypt decryptSerial decryptParallel

encrypt: encrypt.c
	gcc -Wall -O2 -std=c11 encrypt.c -o encrypt

decryptSerial: decryptSerial.c
	gcc -Wall -O2 -std=c11 decryptSerial.c -o decryptSerial

decryptParallel: decryptParallel.c
	mpicc -Wall -O2 -std=c11 decryptParallel.c -o decryptParallel

clean:
	rm -f encrypt decryptSerial decryptParallel