TARGET=main
SRCS=$(TARGET).c 

FLAGS= -O2 -Wall -MMD -pthread
INCLUDE= -I. -I../include
LIBDIR= -L../lib_calculus -L../lib_buffer -L../lib_rt_tasks
LIBS=-lrealtime -lrobo -lm  -lbuf -pthread

CC = gcc
CFLAGS= $(FLAGS) $(INCLUDE)
LDFLAGS= $(LIBDIR) $(LIBS)
LIBFILES= ../lib_rt_tasks/librealtime.a ../lib_calculus/librobo.a ../lib_buffer/libbuf.a

all: $(TARGET)

# main is linked again when one of the libraries changes
$(TARGET) : $(SRCS:.c=.o) $(LIBFILES)
	$(CC) -o $@ $(SRCS:.c=.o) $(LDFLAGS)

%.o : %.c
	$(CC) $(CFLAGS) -c -o $@ $<

-include $(SRCS:.c=.d)

clean:
	rm -f *~ *.bak *.o *.d

distclean:
	rm -f $(TARGET)
