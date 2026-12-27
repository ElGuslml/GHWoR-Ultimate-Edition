#!/bin/sh
# Controllers that come and go while two threads read them (rexglue-sdk/src/hid/sdl3/event_inbox.h), on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -Wall -Wextra -I../rexglue-sdk/src ps5/tests/event-inbox-test.cpp -o "$out/test"
"$out/test"
clang++ -std=c++23 -O1 -g -fsanitize=thread -DNO_CONTROL -Wall -Wextra -I../rexglue-sdk/src ps5/tests/event-inbox-test.cpp -o "$out/test"
"$out/test"
