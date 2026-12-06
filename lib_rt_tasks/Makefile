LIB_EST=librealtime.a
OBJS_LIB= new_gen_u.o kinematics.o gen_torque.o gen_v_cmd_1.o gen_v_cmd_2.o gen_x_bar.o gen_polar.o gen_u_r.o gen_x_r.o logger.o display.o timespec_utils.o rt_utils.o timing.o

FLAGS= -O2 -Wall -MMD -pthread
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