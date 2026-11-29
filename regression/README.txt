To run all regression suites and stress tests sequentially, from the scripts directory, run

$ ./regression_suite

Results are logged to the files regression.log and regression_results.csv.

--------------------------------------
memory usage logging
--------------------------------------

To log memory consumtion during a long run, execute the following in a terminal while the macro is running:
top -b -d 10 | grep --line-buffered "MiB Mem" > top.log

Plot the result for used memory to evaluate memory consumption.


