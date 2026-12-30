# Commit title

feat: listen for beacons most of the time (v0.4.0)

# Commit note

Measure in sections of 10 seconds one after the other instead of 5 seconds every 30 seconds.

- Listen 36 ms of every 60 ms and leave the rest to Thread, so that the values of the scales arrive reliably
- Make the share adjustable with the substitution "scan_window"
- Start a measurement again if its end was not reported within 20 seconds
- Do not listen without a connection to Home Assistant, so that Thread can recover
- Remove the button for fast measurements
