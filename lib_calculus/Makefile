LIB_EST=librobo.a
OBJS_LIB= derivate.o next_x.o inv_matrix.o f_u.o wrap_angle.o

FLAGS= -O2 -Wall -MMD
INCLUDE= -I. -I../include

CC = gcc
CFLAGS= $(FLAGS) $(INCLUDE)

all: $(LIB_EST)

$(LIB_EST) : $(OBJS_LIB)
	ar rcs $@ $^ 

%.o : %.c
	$(CC) $(CFLAGS) -c -o $@ $< 

-include $(OBJS_LIB:.o=.d)

clean: 
	rm -f *~ *.bak *.o *.d

distclean:
	rm -f $(LIB_EST)