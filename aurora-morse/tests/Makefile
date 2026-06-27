CXX      = g++
CXXFLAGS = -std=c++14 -Wall -I.. -DHOST_TESTS

TESTS = test_envelope test_clock test_pattern test_clock_ratio

all: $(TESTS)
	@for t in $(TESTS); do echo "--- $$t ---"; ./$$t; done

$(TESTS): %: %.cpp doctest.h
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f $(TESTS)
