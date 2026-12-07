# Builds the libraries first and main last, always in this order.
# Usage: make          (from the root of the repository)
#        make clean
SUBDIRS= lib_calculus lib_buffer lib_rt_tasks lab

all:
	for dir in $(SUBDIRS); do $(MAKE) -C $$dir || exit 1; done

clean:
	for dir in $(SUBDIRS); do $(MAKE) -C $$dir clean distclean; done

.PHONY: all clean
