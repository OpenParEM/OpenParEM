#!/bin/sh

# Align cases with those in regression/OpenParEM3D/regression_case_list.txt

cd ../OpenParEM3D

cd WR90/straight
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-lossy
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-flipped
OpenParEMg --batch straight-flipped.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-x
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-y
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/straight-rotated-xyz
OpenParEMg --batch straight-rotated.proj
./check_results.sh
cd ../..

cd WR90/shorted
OpenParEMg --batch shorted.proj
./check_results.sh
cd ../..

cd WR90/opened
OpenParEMg --batch opened.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded
OpenParEMg --batch straight-loaded.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded-lossy
OpenParEMg --batch straight-loaded.proj
./check_results.sh
cd ../..

cd WR90/straight-loaded-adaptive
OpenParEMg --batch straight-loaded.proj
#./check_results.sh
cd ../..

cd WR90/straight-loaded-adaptive
OpenParEMg --batch straight-loaded_field.proj
./check_results.sh
cd ../..

cd WR90/straight-asymmetric
OpenParEMg --batch straight-asymmetric.proj
./check_results.sh
cd ../..

cd permeability/rectangular_waveguide
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd partially_filled_rect_waveguide/partially_filled_rect_waveguide_lossless
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd partially_filled_rect_waveguide/partially_filled_rect_waveguide_lossy
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd permeability/partially_filled_rect_waveguide
OpenParEMg --batch part.proj
./check_results.sh
cd ../..

cd antenna/dipole
OpenParEMg --batch dipole.proj
./check_results.sh
cd ../..

cd antenna/patch
OpenParEMg --batch patch.proj
./check_results.sh
cd ../..

cd antenna/square_monopole
OpenParEMg --batch square-planar_12GHz.proj
./check_results.sh
cd ../..

cd WR75/dielectric-loading
OpenParEMg --batch dielectric-loading.proj
./check_results.sh
cd ../..

cd WR75/T-Junction
OpenParEMg --batch T-Junction.proj
./check_results.sh
cd ../..

cd slotline/step
OpenParEMg --batch step2.proj
#./check_results.sh
cd ../..

cd slotline/step
OpenParEMg --batch step2_field.proj
./check_results.sh
cd ../..

cd microstrip/bridge
OpenParEMg --batch bridge_3p78.proj
./check_results.sh
cd ../..

cd WR90/tee
OpenParEMg --batch tee.proj
./check_results.sh
cd ../..

cd WR90/straight-adaptive
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/straight-adaptive-reuse
OpenParEMg --batch straight.proj
./check_results.sh
cd ../..

cd WR90/shorted-adaptive
OpenParEMg --batch shorted.proj
#./check_results.sh
cd ../..

cd WR90/shorted-adaptive
OpenParEMg --batch shorted_field.proj
./check_results.sh
cd ../..

cd stripline/Simonovich_stripline
OpenParEMg --batch Simonovich_stripline.proj
./check_results.sh
cd ../..

cd WR90/straight-steps/small
OpenParEMg --batch straight-steps.proj
./check_results.sh
cd ../../..

cd WR90/straight-steps/small-renorm
OpenParEMg --batch straight-steps.proj
./check_results.sh
cd ../../..

cd microstrip/filter
OpenParEMg --batch filter.proj
./check_results.sh
cd ../..

cd microstrip/single_line_short_PI
OpenParEMg --batch single.proj
./check_results.sh
cd ../..

cd microstrip/single_line_short_PV
OpenParEMg --batch single.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_modal
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_line_mixed
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_line
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_modal
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_line_mixed
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_line
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

cd stripline/differential_pair_via_rot1_line_mixed
OpenParEMg --batch diffPair.proj
./check_results.sh
cd ../..

