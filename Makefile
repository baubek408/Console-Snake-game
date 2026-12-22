NAME      = snake
CXX       = c++
CXXFLAGS  = -std=c++17 -Wall -Wextra -Werror -pedantic
TESTFLAGS = -g -fsanitize=address,undefined

SRC       = src/game.cpp src/input.cpp src/render.cpp src/best_score.cpp
HEADERS   = $(wildcard src/*.hpp)
OBJ       = $(SRC:src/%.cpp=build/%.o) build/terminal.o build/main.o
TEST_OBJ  = $(SRC:src/%.cpp=build/test/%.o) build/test/tests.o

all: $(NAME)

$(NAME): $(OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

build/%.o: src/%.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -O2 -c $< -o $@

# Tests are built separately with sanitizers, which catch memory errors at run time.
build/test/%.o: src/%.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(TESTFLAGS) -c $< -o $@

build/test/tests.o: tests/tests.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(TESTFLAGS) -c $< -o $@

build/run_tests: $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) $(TESTFLAGS) $^ -o $@

test: build/run_tests
	./build/run_tests

clean:
	rm -rf build

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all test clean fclean re
