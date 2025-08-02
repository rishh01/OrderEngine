CXX = g++
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -pthread
LDFLAGS = -lws2_32

SOURCES = src/main.cpp src/order_book.cpp src/parser.cpp src/logger.cpp
OBJECTS = $(SOURCES:.cpp=.o)
TARGET = order_engine.exe

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: test_order_book.exe

test_order_book.exe: tests/test_order_book.cpp src/order_book.cpp src/parser.cpp src/logger.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	del /Q src\*.o tests\*.o *.exe 2>nul || true

run: $(TARGET)
	./$(TARGET) 8080 