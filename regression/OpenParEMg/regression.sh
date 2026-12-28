#!/bin/sh

# Align cases with those in regression/OpenParEM3D/regression_case_list.txt

cd ../OpenParEM3D

#--------------------------------------------------------------------------
# remove lock files
#--------------------------------------------------------------------------

find . -name ".*.lock" -exec rm {} \;

#--------------------------------------------------------------------------
# remove any Windows CR that may have been instroduced
#--------------------------------------------------------------------------

find .. -type f \( \
    -name "*.proj" -o \
    -name "*.msh" -o \
    -name "*.opd" -o \
    -name "*_ports.txt" -o \
    -name "*_cases.csv" -o \
    -name "*_modes.txt" -o \
    -name "*_materials.txt" -o \
    -name "*.sh" \
\) -exec sed -i 's/\r$//' {} +

#--------------------------------------------------------------------------
# run cases
#--------------------------------------------------------------------------

cd WR90/straight
pwd
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-lossy
pwd
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-flipped
pwd
OpenParEMg --batch straight-flipped.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-x
pwd
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-y
pwd
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-xyz
pwd
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/shorted
pwd
OpenParEMg --batch shorted.proj
./check_results.sh
cd ../..

cd WR90/opened
pwd
OpenParEMg --batch opened.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded
pwd
OpenParEMg --batch straight-loaded.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded-lossy
pwd
OpenParEMg --batch straight-loaded.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded-adaptive
pwd
OpenParEMg --batch straight-loaded.proj
#./check_results.sh
cd ../..

cd WR90/straight-loaded-adaptive
pwd
OpenParEMg --batch straight-loaded_field.proj
./check_results.sh
cd ../..

cd WR90/straight-asymmetric
pwd
OpenParEMg --batch straight-asymmetric.proj
./check_results.sh
cd ../..

cd permeability/rectangular_waveguide
pwd
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd partially_filled_rect_waveguide/partially_filled_rect_waveguide_lossless
pwd
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd partially_filled_rect_waveguide/partially_filled_rect_waveguide_lossy
pwd
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd permeability/partially_filled_rect_waveguide
pwd
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd antenna/dipole
pwd
OpenParEMg --batch dipole.proj
./check_results.sh
cd ../..

cd antenna/patch
pwd
OpenParEMg --batch patch.proj
./check_results.sh
cd ../..

cd antenna/square_monopole
pwd
OpenParEMg --batch square-planar_12GHz.proj
./check_results.sh
cd ../..

cd WR75/dielectric-loading
pwd
OpenParEMg --batch dielectric-loading.proj
./check_results.sh
cd ../..

cd WR75/T-Junction
pwd
OpenParEMg --batch T-Junction.proj
./check_results.sh
cd ../..

cd slotline/step
pwd
OpenParEMg --batch step2.proj
#./check_results.sh
cd ../..

cd slotline/step
pwd
OpenParEMg --batch step2_field.proj
./check_results.sh
cd ../..

cd microstrip/bridge
pwd
OpenParEMg --batch bridge_3p78.proj
./check_results.sh
cd ../..

cd WR90/tee
pwd
OpenParEMg --batch tee.proj
./check_results.sh
cd ../..

cd WR90/straight-adaptive
pwd
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-adaptive-reuse
pwd
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/shorted-adaptive
pwd
OpenParEMg --batch shorted.proj
#./check_results.sh
cd ../..

cd WR90/shorted-adaptive
pwd
OpenParEMg --batch shorted_field.proj
./check_results.sh
cd ../..

cd stripline/Simonovich_stripline
pwd
OpenParEMg --batch Simonovich_stripline.proj
./check_results.sh
cd ../..

cd WR90/straight-steps/small
pwd
OpenParEMg --batch straight-steps.proj
./check_results.sh
cd ../../..

cd WR90/straight-steps/small-renorm
pwd
OpenParEMg --batch straight-steps.proj
./check_results.sh
cd ../../..

cd microstrip/filter
pwd
OpenParEMg --batch filter.proj
./check_results.sh
cd ../..

cd microstrip/single_line_short_PI
pwd
OpenParEMg --batch single.proj
./check_results.sh
cd ../..

cd microstrip/single_line_short_PV
pwd
OpenParEMg --batch single.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_modal
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_line_mixed
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_line
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_modal
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_line_mixed
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_line
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_rot1_line_mixed
pwd
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd ../OpenParEMg
