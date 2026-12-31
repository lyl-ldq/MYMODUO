CXXFLAGS = -std=c++20 -g -I../include -pthread
LDLIBS   = -L../lib -Wl,-rpath,'$$ORIGIN/../lib' -lmymuduo

TARGETS=testserver testclient

all:$(TARGETS)

testserver: testserver.cpp
	g++ $(CXXFLAGS) $< -o $@ $(LDLIBS) -pthread

testclient: testclient.cpp
	g++ $(CXXFLAGS) $< -o $@ $(LDLIBS) -pthread

.PHONY: clean
clean:
	rm -f $(TARGETS)
