Note: The regression tests are set up to exercise and to check setop options for OpenParEM3D, so the setups do not necessarily
      demonstrate the best way to set a up a problem.

1. check on project files

   proj_search has output.show.license | grep true
   proj_search has debug.show.mode.definitions | grep true
   proj_search has debug.show.impedance.details | grep true
   proj_search has debug.tempfiles.keep | grep true
   proj_search has project.save.fields | grep true
   proj_search has test.create.cases | grep true
   proj_search has debug.save.port.fields | grep true
   proj_search has debug.tempfiles.keep | grep true

   Generally, these should be false to minimize disk usage.

2. To set up a project:

   Linux:
   $ mpirun -np N OpenParEM2D *.proj
   $ mv *_prototype_test_cases.csv *_test_cases.csv
   $ Edit the file *_test_cases.csv as desired.
   $ Set test.create.cases to false

   Windows:

3. To check a project for errors:

   Linux:
   $ process3D.sh project.proj N

   Windows:
   $ process3D_sh project.proj N

4. To check errors in all projects, from the regression directory:

   NOTE: Edit regression_case_list.txt and change the core counts
         to align to the physical core count on the computer before
         running the regression script.

   Linux:
   $ regression >& regression.log

   Windows:
   $ regression > regression.log 2>&1

5. To check the files for issues, run:

   Linux:
   $ ./check.sh

   Windows:

6. To add projects to the regression suite, add a line to

   regression_case_list.txt

7. To clean up directories after a regression run, from the regression directory:

   Linux:
   $ find -type d -exec project_cleanup.sh {} \;

   WARNING: Will remove 'regression_results.csv' and 'regression.log', so save these first.

   Windows:
