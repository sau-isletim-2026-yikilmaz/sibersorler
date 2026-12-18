# Isletim Sistemleri Donem Projesi - Uretici/Tuketici + Kilitlenme Tespiti
#   make       -> ./prodcons dosyasini uretir
#   make run   -> ornek yapilandirma ile calistirir
#   make clean -> derleme ciktisini siler

CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -D_GNU_SOURCE -Isrc
SRCS = $(wildcard src/*.c) $(wildcard src/common/*.c)
TARGET = prodcons

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

run: $(TARGET)
	./$(TARGET) configs/ornek.txt

clean:
	rm -f $(TARGET)
