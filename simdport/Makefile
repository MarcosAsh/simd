CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wshadow -Wdeclaration-after-statement

OBJS = main.o card.o port.o

simdport: $(OBJS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): simdport.h

.PHONY: clean
clean:
	rm -f simdport $(OBJS)
