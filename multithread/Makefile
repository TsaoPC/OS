CXX    := gcc
CFLAG  := -D_GNU_SOURCE

LIB    := -lpthread -lrt

SOURCE := sched_demo_313552050.c
TARGET := sched_demo_313552050

.PHONY: default clean

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CXX) $(CFLAG) $^ -o $@ $(LIB)
	chmod u+x sched_demo_313552050

clean: 
	rm $(TARGET)