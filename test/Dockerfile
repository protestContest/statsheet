# The test harness runs the engine core as a 32-bit ARM Linux program (statlang
# keeps pointers in i32 values, so the host build must have 32-bit pointers).
FROM alpine:3.20
RUN apk add --no-cache build-base binutils
