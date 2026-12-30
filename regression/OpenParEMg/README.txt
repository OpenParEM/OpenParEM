Stress tests and regression.

Note that the macro language is not fully developed with all possible options,
plus it has very limited error detection and reporting.

--------------------------------------
regression
--------------------------------------

NOTE: Change the number of cores in the test cases to align with the physical
      core count on the computer before running the regression suite.  In the
      example below, the core counts are changed from the default 12 to 8 to 
      run on a smaller machine.

Linux:
$ change_core_count.sh . 12 8
$ ./regression.sh >& regression.log

Windows:
$ change_core_count . 12 8
$ .\regression > regression.log 2>&1

--------------------------------------
stress_test.opm
--------------------------------------

The file stress_test.opm is for stress testing the user interface by exercising drawing functions in long loops.
A successful result is one where OpenParEMg completes the macro while memory consumption barely grows.

Run as a macro inside OpenParEMg.

--------------------------------------
WR90/straight/macro_build/straight.opm
--------------------------------------

The straight.opm macro is for testing the complete building of a real simulation, running it, and checking the results.
A successful result is one where OpenParEMg completes the macro while memory consumption stays static and the check_results.sh
script produces no errors.

Run as a macro inside OpenParEMg.

--------------------------------------
memory usage logging
--------------------------------------

Linux only:

To log memory consumtion during a long run, execute the following in a terminal while the macro is running:
top -b -d 10 | grep --line-buffered "MiB Mem" > top.log

Plot the result for used memory to evaluate memory consumption.



