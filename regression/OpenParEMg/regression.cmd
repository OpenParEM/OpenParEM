@echo off
rem Align cases with those in regression/OpenParEM3D/regression_case_list.txt

cd ..\OpenParEM3D

rem ******************************************************************
rem remove lock files
rem ******************************************************************

del /s /q /f /a ".*.lock"

rem ******************************************************************
rem run test cases
rem ******************************************************************

cd WR90\straight
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight.proj
call check_results
cd ..\..

cd WR90\straight-lossy
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight.proj
call check_results
cd ..\..

cd WR90\straight-flipped
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-flipped.proj
call check_results
cd ..\..

cd WR90\straight-rotated-x
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-rotated.proj
call check_results
cd ..\..

cd WR90\straight-rotated-y
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-rotated.proj
call check_results
cd ..\..

cd WR90\straight-rotated-xyz
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-rotated.proj
call check_results
cd ..\..

cd WR90\shorted
echo %CD%
mpiexec -np 1 OpenParEMg --batch shorted.proj
call check_results
cd ..\..

cd WR90\opened
echo %CD%
mpiexec -np 1 OpenParEMg --batch opened.proj
call check_results
cd ..\..

cd WR90\straight-loaded
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-loaded.proj
call check_results
cd ..\..

cd WR90\straight-loaded-lossy
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-loaded.proj
call check_results
cd ..\..

cd WR90\straight-loaded-adaptive
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-loaded.proj
rem call check_results
cd ..\..

cd WR90\straight-loaded-adaptive
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-loaded_field.proj
call check_results
cd ..\..

cd WR90\straight-asymmetric
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-asymmetric.proj
call check_results
cd ..\..

cd permeability\rectangular_waveguide
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight.proj
call check_results
cd ..\..

cd partially_filled_rect_waveguide\partially_filled_rect_waveguide_lossless
echo %CD%
mpiexec -np 1 OpenParEMg --batch part.proj
call check_results
cd ..\..

cd partially_filled_rect_waveguide\partially_filled_rect_waveguide_lossy
echo %CD%
mpiexec -np 1 OpenParEMg --batch part.proj
call check_results
cd ..\..

cd permeability\partially_filled_rect_waveguide
echo %CD%
mpiexec -np 1 OpenParEMg --batch part.proj
call check_results
cd ..\..

cd antenna\dipole
echo %CD%
mpiexec -np 1 OpenParEMg --batch dipole.proj
call check_results
cd ..\..

cd antenna\patch
echo %CD%
mpiexec -np 1 OpenParEMg --batch patch.proj
call check_results
cd ..\..

cd antenna\square_monopole
echo %CD%
mpiexec -np 1 OpenParEMg --batch square-planar_12GHz.proj
call check_results
cd ..\..

cd WR75\dielectric-loading
echo %CD%
mpiexec -np 1 OpenParEMg --batch dielectric-loading.proj
call check_results
cd ..\..

cd WR75\T-Junction
echo %CD%
mpiexec -np 1 OpenParEMg --batch T-Junction.proj
call check_results
cd ..\..

cd slotline\step
echo %CD%
mpiexec -np 1 OpenParEMg --batch step2.proj
rem call check_results
cd ..\..

cd slotline\step
echo %CD%
mpiexec -np 1 OpenParEMg --batch step2_field.proj
call check_results
cd ..\..

cd microstrip\bridge
echo %CD%
mpiexec -np 1 OpenParEMg --batch bridge_3p78.proj
call check_results
cd ..\..

cd WR90\tee
echo %CD%
mpiexec -np 1 OpenParEMg --batch tee.proj
call check_results
cd ..\..

cd WR90\straight-adaptive
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight.proj
call check_results
cd ..\..

cd WR90\straight-adaptive-reuse
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight.proj
call check_results
cd ..\..

cd WR90\shorted-adaptive
echo %CD%
mpiexec -np 1 OpenParEMg --batch shorted.proj
rem call check_results
cd ..\..

cd WR90\shorted-adaptive
echo %CD%
mpiexec -np 1 OpenParEMg --batch shorted_field.proj
call check_results
cd ..\..

cd stripline\Simonovich_stripline
echo %CD%
mpiexec -np 1 OpenParEMg --batch Simonovich_stripline.proj
call check_results
cd ..\..

cd WR90\straight-steps\small
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-steps.proj
call check_results
cd ..\..\..

cd WR90\straight-steps\small-renorm
echo %CD%
mpiexec -np 1 OpenParEMg --batch straight-steps.proj
call check_results
cd ..\..\..

cd microstrip\filter
echo %CD%
mpiexec -np 1 OpenParEMg --batch filter.proj
call check_results
cd ..\..

cd microstrip\single_line_short_PI
echo %CD%
mpiexec -np 1 OpenParEMg --batch single.proj
call check_results
cd ..\..

cd microstrip\single_line_short_PV
echo %CD%
mpiexec -np 1 OpenParEMg --batch single.proj
call check_results
cd ..\..

cd stripline\differential_pair_modal
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_line_mixed
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_line
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_via_modal
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_via_line_mixed
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_via_line
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd stripline\differential_pair_via_rot1_line_mixed
echo %CD%
mpiexec -np 1 OpenParEMg --batch diffPair.proj
call check_results
cd ..\..

cd ../OpenParEMg
