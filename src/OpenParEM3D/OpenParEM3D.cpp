////////////////////////////////////////////////////////////////////////////////
//                                                                            //
//    OpenParEM3D - A fullwave 3D electromagnetic simulator.                  //
//    Copyright (C) 2026 Brian Young                                          //
//                                                                            //
//    This program is free software: you can redistribute it and/or modify    //
//    it under the terms of the GNU General Public License as published by    //
//    the Free Software Foundation, either version 3 of the License, or       //
//    (at your option) any later version.                                     //
//                                                                            //
//    This program is distributed in the hope that it will be useful,         //
//    but WITHOUT ANY WARRANTY; without even the implied warranty of          //
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           //
//    GNU General Public License for more details.                            //
//                                                                            //
//    You should have received a copy of the GNU General Public License       //
//    along with this program.  If not, see <http://www.gnu.org/licenses/>.   //
//                                                                            //
////////////////////////////////////////////////////////////////////////////////

#include "mfem.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <complex>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <chrono>
#include <unistd.h>
#include <HYPRE.h>
#include <csignal>
#include "port.hpp"
#include "fem3D.hpp"
#include "results.hpp"
#include "project.h"
#include "jobrelated.hpp"
#include "OpenParEMmaterials.hpp"
#include "frequencyPlan.hpp"
#include "license.hpp"
#include "mesh.hpp"
#include "petscErrorHandler.hpp"
#include "fileCleanup.hpp"
#include "commandLine.hpp"

using namespace std;
using namespace mfem;

int version_major=2;
int version_minor=2;
int version_patch=2;

extern "C" void init_project (struct projectData *);
extern "C" int load_project_file(const char*, projectData*, const char*);
extern "C" void print_project (struct projectData *, struct projectData *, const char *);
extern "C" void free_project(projectData*);
extern "C" char* get_project_name (const char *filename);
extern "C" int calculate_S (char *);
extern "C" int is_converged (struct projectData *, double, double);
extern "C" void prefix ();
extern "C" char* get_prefix_text ();
extern "C" void set_prefix_text (char *);

// for executable search

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static int executable_exists(const char *exe_name) {
    char full_path[MAX_PATH];
    // Automatically appends ".exe" if missing and searches CWD + Windows PATH
    DWORD len = SearchPathA(NULL, exe_name, ".exe", MAX_PATH, full_path, NULL);
    return (len > 0 && len < MAX_PATH);
}
#else
#include <stdlib.h>

static int executable_exists(const char *exe_name) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "command -v %s >/dev/null 2>&1", exe_name);
    return (system(cmd) == 0);
}
#endif


extern "C" void checkForAbort();
extern "C" int checkForStop();


// globals to work with the signal handler
extern "C" char *lockfile;
std::filesystem::path currentPath;

// globals to work with the abort handler
extern "C" MPI_Request abortRequest;
extern "C" MPI_Request stopRequest;

double edgeLength (double *a, double *b)
{
   return sqrt((a[0]-b[0])*(a[0]-b[0])+
               (a[1]-b[1])*(a[1]-b[1])+
               (a[2]-b[2])*(a[2]-b[2]));
}

void get_edgeLengthsPerWavelength (ParMesh *pmesh, double frequency, Vector er, Vector mur, double *shortest, double *longest)
{
   double eps0=8.8541878176e-12;

   *shortest=DBL_MAX;
   *longest=0;

   int i=0;
   while (i < pmesh->GetNE()) {

      int attribute=pmesh->GetAttribute(i);
      double velocity=1/sqrt(eps0*er[attribute-1]*4e-7*M_PI*mur[attribute-1]);
      double wavelength=velocity/frequency;

      Array<int> vertices;
      pmesh->GetElementVertices(i,vertices);

      int j=0;
      while (j < vertices.Size()) {

         double *coordsj=pmesh->GetVertex(vertices[j]);

         int k=0;
         while (k < vertices.Size()) {
            if (k != j) {
               double *coordsk=pmesh->GetVertex(vertices[k]);
               double length=edgeLength(coordsj,coordsk)/wavelength;
               if (length > *longest) *longest=length;
               if (length < *shortest) *shortest=length;
            }
            k++;
         }
         j++;
      }
      i++;
   }
}

void help () {
   PetscPrintf(PETSC_COMM_WORLD,"usage: OpenParEM3D [--help] filename [logfile]\n");
   PetscPrintf(PETSC_COMM_WORLD,"       --help      : Print this help text; can also use -h, --h, and -help\n");
   PetscPrintf(PETSC_COMM_WORLD,"       filename    : Filename of an OpenParEM setup file.\n");
   PetscPrintf(PETSC_COMM_WORLD,"       logfile     : Output is redirected to the given file.  Note that the file is over-written.\n");
   PetscPrintf(PETSC_COMM_WORLD,"\nOpenParEM3D is a full-wave 3D electromagnetic solver.\n");
   PetscPrintf(PETSC_COMM_WORLD,"Version %d.%d.%d\n",version_major,version_minor,version_patch);

   // get the MPI version
   char version_string[MPI_MAX_LIBRARY_VERSION_STRING];
   int resultlen;
   MPI_Get_library_version(version_string, &resultlen);
   PetscPrintf(PETSC_COMM_WORLD,"%s\n",version_string);
}

bool print_mesh_quality_message (ParMesh *pmesh, struct projectData *projData)
{
   double h_min,h_max,kappa_min,kappa_max;
   pmesh->GetCharacteristics(h_min, h_max, kappa_min, kappa_max);
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"      mesh worst element aspect ratio: %g",kappa_max);
   if (kappa_max < 5) {PetscPrintf(PETSC_COMM_WORLD," < target: 5\n");}
   else {PetscPrintf(PETSC_COMM_WORLD," > target: 5\n");}

   if (kappa_max > projData->mesh_quality_limit) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"         ERROR3005: aspect ratio > limit: %g\n",projData->mesh_quality_limit);
      return true;
   }

   return false;
}


void isOpenParEM2Dreachable ()
{
   int fail=0;
   PetscMPIInt rank,size;
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);
   MPI_Comm_size(PETSC_COMM_WORLD, &size);

   if (rank == 0) {
      if (!executable_exists("OpenParEM2D")) fail=1;

      int i=1;
      while (i < size) {
         MPI_Send(&fail,1,MPI_INT,i,304,PETSC_COMM_WORLD);
         i++;
      }
   } else {
      MPI_Recv(&fail,1,MPI_INT,0,304,PETSC_COMM_WORLD,MPI_STATUS_IGNORE);
   }

   if (fail) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD, "ERROR3008: OpenParEM2D not found.\n");
      PetscFinalize();
      exit(1);
   }

   MPI_Barrier(PETSC_COMM_WORLD);
}

// status: 0 normal completion; 1 error
void signalFinished (int status)
{
   PetscMPIInt rank;
   MPI_Comm_rank(PETSC_COMM_WORLD,&rank);

   MPI_Comm parent; 
   MPI_Comm_get_parent(&parent);

   if (parent == MPI_COMM_NULL) return; 
   if (rank == 0) { 

      // send signal that the simulation is finished
      //std::cout << "OpenParEM3D send 310000" << std::endl; std::cout.flush();
      MPI_Send(&status,1,MPI_INT,0,310000,parent);
      //std::cout << "OpenParEM3D send 320000" << std::endl; std::cout.flush();
      MPI_Send(&status,1,MPI_INT,0,320000,parent);

      // GUI must unblock these two signals
      //std::cout << "OpenParEM3D wait for 300000" << std::endl; std::cout.flush();
      MPI_Wait(&stopRequest,MPI_STATUS_IGNORE);
      //std::cout << "OpenParEM3D wait for 300001" << std::endl; std::cout.flush();
      MPI_Wait(&abortRequest,MPI_STATUS_IGNORE);

      //std::cout << "OpenParEM3D free stopRequest" << std::endl; std::cout.flush();
      MPI_Request_free(&stopRequest);
      //std::cout << "OpenParEM3D free abortRequest" << std::endl; std::cout.flush();
      MPI_Request_free(&abortRequest);
      //std::cout << "OpenParEM3D return from signalFinished" << std::endl; std::cout.flush();
   }
}

void load_project_file (const char *projFile, struct projectData *defaultData, struct projectData *projData,
                        char *lockfile, chrono::steady_clock::time_point job_start_time)
{
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"   loading project file \"%s\"\n",projFile);

   init_project (defaultData);
   init_project (projData);

   if (load_project_file (projFile,projData,"   ")) {
      MPI_Bcast (&(projData->debug_show_project),1,MPI_INT,0,PETSC_COMM_WORLD);
      if (projData->debug_show_project) {print_project (projData,defaultData,"      ");}
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (projData->debug_show_project) {print_project (projData,defaultData,"      ");}
}

bool saveSerialMesh (struct projectData *projData, MeshMaterialList *meshMaterials, ParMesh *pmesh)
{
   PetscMPIInt rank;
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   stringstream ssMesh;
   ssMesh << "refined_" << projData->mesh_file;

   Mesh mesh=pmesh->GetSerialMesh(0);
   if (rank == 0) {

      // native MFEM mesh format
      //mesh.Save(ssMesh.str());

      // gmsh format
      if (!WriteGmsh22(mesh,ssMesh.str(),meshMaterials->getMaterialNames())) {
         return true;
      }
   }

   // required materials output when using the native MFEM mesh format
   //stringstream ssRegions;
   //ssRegions << "materials_for_refined_" << projData->mesh_file;
   //bool retval=meshMaterials->saveRegionsFile (ssRegions.str().c_str());
   //if (retval) return true;

   return false;
}

PetscErrorCode petscErrorHandler(MPI_Comm comm, int line, const char *file, const char *func,
                                 PetscErrorCode n, PetscErrorType p, const char *mess, void *ctx)
{
    // 55 PETSc out of memory
    // 76 MUMPS out of memory

    // out of memory
    if (n == 55 || n == 76) {
       prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3252: Out of memory. %s bytes.\n",mess);
    }

    // details for potential future enhancement
    //fprintf(stderr, "A PETSc Error occurred in function %s at line %d in file %s\n", func, line, file);
    //fprintf(stderr, "Error code: %d, Message: %s\n", n, mess);

    // optional call to the default PETSc error handler
    //PetscTraceBackErrorHandler(comm, line, file, func, n, p, mess, ctx);

    return 1;
}

int main(int argc, char *argv[])
{
   double eps0=8.8541878176e-12;
   const char *projFile;
   char *prefix_text;
   struct projectData projData,defaultData;
   BoundaryDatabase boundaryDatabase;
   FrequencyPlan frequencyPlan;
   MeshMaterialList meshMaterials;
   MaterialDatabase materialDatabase;
   vector<ParSubMesh> parSubMeshesPort;      // for ports
   ResultDatabase resultDatabase;
   PatternDatabase patternDatabase;
   GammaDatabase gammaDatabase;
   vector<DifferentialPair *> aggregateList;
   bool hasLogFile;
   int gracefulExit=0;
   CommandLine commandLine;

   // command line
   std::vector<std::string> arguments;
   int i=0;
   while (i < argc) {
      arguments.push_back(std::string(argv[i]));
      i++;
   }
   commandLine.set_arguments(&arguments);

   // timing
   chrono::steady_clock::time_point job_start_time=chrono::steady_clock::now();

   // current path
   currentPath=std::filesystem::current_path();

   // Initialize Petsc and MPI

   PetscInitializeNoArguments();

   PetscMPIInt size,rank;
   MPI_Comm_size(PETSC_COMM_WORLD, &size);
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   MPI_Comm parent;
   MPI_Comm_get_parent (&parent);

   MPI_Barrier(PETSC_COMM_WORLD);

   // look for a stop signal
   int stopSignal;
   if (parent != MPI_COMM_NULL && rank == 0) { 
      MPI_Irecv(&stopSignal,1,MPI_INT,0,300000,parent,&stopRequest);
   }

   // look for an abort signal
   int abortSignal;
   if (parent != MPI_COMM_NULL && rank == 0) {
      MPI_Irecv(&abortSignal,1,MPI_INT,0,300001,parent,&abortRequest);
   }

   prefix_text=(char *)malloc(256*sizeof(char));
   snprintf(prefix_text,256,"%s","");
   set_prefix_text(prefix_text);

   // get the working directory
   if (parent != MPI_COMM_NULL) {
      int length;
      MPI_Recv(&length,1,MPI_INT,0,10,parent,MPI_STATUS_IGNORE);

      char *workingDir=(char *)malloc((length+1)*sizeof(char));
      MPI_Recv(workingDir,length,MPI_CHAR,0,11,parent,MPI_STATUS_IGNORE);
      workingDir[length]='\0';

      if (workingDir) {
         if (chdir(workingDir) != 0) {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3248: Failed to change to the working directory \"%s\".\n",workingDir);
            signalFinished(1);
            exit_job_on_error (job_start_time,lockfile,true,2);
         }
         free(workingDir);
      }
   }

   // trap PETSc errors to enable graceful exit, primarily for out-of-memory errors
   struct applicationContext appCtx;
   PetscErrorCode ierr = PetscPushErrorHandler(petscErrorHandler, NULL); CHKERRQ(ierr);

   // MFEM error handling supporting try/catch
   mfem::ErrorAction(mfem::MFEM_ERROR_THROW);

   // parse inputs
   if (commandLine.parse()) {
      if (rank == 0) {
         std::cout << "ERROR2000: Command line is incorrectly formatted." << std::endl;
         help();
         PetscFinalize();
         exit(1);
      }
   }  
   //commandLine.print();
   
   // help
   if (commandLine.help()) {
      help();
      PetscFinalize();
      exit(0);
   }

   // valid input file 
   if (!commandLine.is_OpenParEM3D_project()) {
      std::cout << "ERROR3001: The supplied project file is not the correct format." << std::endl;
      PetscFinalize();
      exit(1);
   }

   // log file - redirect stdout if a log name is provided
   hasLogFile=false;
   if (commandLine.has_logFilename()) {
      hasLogFile=true;
      std::ios_base::sync_with_stdio(true);

      std::ofstream clearLog(argv[2],std::ios::trunc);
      std::FILE* stream=std::freopen(commandLine.get_logFilename().c_str(),"a",stdout);  // append
      if (stream == nullptr) {
         if (rank == 0) {
            std::cout << "ERROR3043: Failed to redirect stdout to log file \"" << argv[2] << "\"." << std::endl;
         }
         PetscFinalize();
         exit(1);
      }
   }

   // project kickoff

   if (!commandLine.get_directory().empty()) {
      std::error_code ec;
      std::filesystem::current_path(commandLine.get_directory(),ec);
      if (ec) {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2211: Failed to switch to the project directory.\n");
         signalFinished(1);
         exit_job_on_error (job_start_time,lockfile,true,2);
      }
   }

   std::string projFileString=commandLine.get_filename();
   projFile=projFileString.c_str();
   char *baseName=get_project_name(projFile);
   print_copyright_notice ("OpenParEM3D",version_major,version_minor,version_patch);
   lockfile=create_lock_file(baseName);
   isOpenParEM2Dreachable();

   appCtx.job_start_time=job_start_time;
   appCtx.lockfile=lockfile;
   appCtx.tool=3; // for OpenParEM3D

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"Setting up ...\n");

   // project
   checkForAbort();
   load_project_file(projFile,&defaultData,&projData,lockfile,job_start_time);
   projData.version_major=version_major;
   projData.version_minor=version_minor;
   projData.version_patch=version_patch;
   if (projData.output_show_license) {
      print_license();
      signalFinished(0);
      exit_job (job_start_time,lockfile,true,3);
   }
   //show_memory (projData.debug_show_memory, "   ");

   // frequency scaling for outputs
   resultDatabase.set_frequencyScale(&projData);

   // materials
   if (materialDatabase.load_materials(projData.materials_global_path,projData.materials_global_name,
                                       projData.materials_local_path,projData.materials_local_name,
                                       projData.materials_check_limits)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (projData.debug_show_materials) {materialDatabase.print("   ");}

   // mesh

   checkForAbort();
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"   loading mesh file \"%s\"\n",projData.mesh_file);
   if (!projData.materials_check_limits) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Skipping limit checks on material values\n");}
   if (meshMaterials.load(projData.mesh_file,3)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   //meshMaterials.print();

   Mesh mesh;
   std::ifstream inputFile(projData.mesh_file);
   if (inputFile.is_open()) {
      try {
         mesh.Load(inputFile,1,1);
      } catch (const std::exception& e) {
         inputFile.close();
         PetscSynchronizedFlush(PETSC_COMM_WORLD,PETSC_STDOUT);
         MPI_Barrier(PETSC_COMM_WORLD);
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3247: Failed to load the mesh.\n");
         signalFinished(1);
         exit_job_on_error (job_start_time,lockfile,true,3);
      }
      inputFile.close();
   } else {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3251: Failed to open the mesh file for reading.\n");
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }

   //   mesh.ScaleElements(0.001);    // hard coded for now to convert from mm to m.  - ToDo - Generalize, but ScaleElements may be broken.
   int dim=mesh.Dimension();
   if (! (dim == 3)) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3011: Mesh must be 3-dimensional.\n");
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   reset_attributes(&mesh,nullptr,&meshMaterials);

   // boundaries

   checkForAbort();
   if (boundaryDatabase.load(projData.port_definition_file,projData.solution_check_closed_loop)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (boundaryDatabase.checkSportNumbering()) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   boundaryDatabase.assignAttributes(&mesh);
   if (boundaryDatabase.snapToMeshBoundary(&mesh)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (boundaryDatabase.check_overlaps()) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (boundaryDatabase.alignRadiationNormals()) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   boundaryDatabase.set2DModeNumbers();
   boundaryDatabase.aggregateDifferentialPairList(&aggregateList);

   boundaryDatabase.fillIntegrationPoints();

   if (boundaryDatabase.hasRadiationBoundary() && projData.inputAntennaPatternsCount == 0) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"INFO: A radiation boundary is specified, but no antenna plot patterns are defined.\n");
   }

   if (!boundaryDatabase.hasRadiationBoundary() && projData.inputAntennaPatternsCount > 0) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3012: A radiation boundary is not specified, but an antenna plot pattern is defined.\n");
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }

   // clean up from any prior run
   delete_stale_files(baseName,boundaryDatabase.get_SportCount());

   // scale checks for basic error detection
   ParMesh *pmesh=nullptr;
   if (check_field_points (projFile,&mesh,pmesh,projData.fem_order,3,
                           projData.field_points_count,projData.field_points_x,projData.field_points_y,projData.field_points_z)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (boundaryDatabase.check_scale(&mesh,projData.fem_order)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (hasLogFile) boundaryDatabase.setHasLogfile();

   // boundary and mesh linkage
   checkForAbort();
   if (boundaryDatabase.createDefaultBoundary(&projData,&mesh,&materialDatabase,&boundaryDatabase)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (boundaryDatabase.markMeshBoundaries (&mesh)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (projData.debug_show_port_definitions) boundaryDatabase.print();

   // mesh and mesh materials consistency check
   if (mesh.attributes.Max() != meshMaterials.size()) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3068: Mesh file \"%s\" does not include the correct number of regions for material definitions.\n",projData.mesh_file);
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"       The $PhysicalNames block should have %d entries, but only %d were found\n.",
                                           mesh.attributes.Max()+1,meshMaterials.size()+1);
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }

   // vectors to hold material properties per distinct material region
   Vector Negko2ReRelativePermittivity(mesh.attributes.Max());
   Vector Negko2ImRelativePermittivity(mesh.attributes.Max());
   Vector InvMur(mesh.attributes.Max());
   Vector InvOmegaMu(mesh.attributes.Max());
   Vector mur(mesh.attributes.Max());
   Vector er(mesh.attributes.Max());
   Vector ReInvOmegaEr(mesh.attributes.Max());
   Vector ImInvOmegaEr(mesh.attributes.Max());

   //show_memory (projData.debug_show_memory,"");

   // set up the frequency plan
   checkForAbort();
   if (frequencyPlan.assemble(projData.refinement_frequency,projData.inputFrequencyPlansCount,projData.inputFrequencyPlans)) {
      signalFinished(1); 
      exit_job_on_error (job_start_time,lockfile,true,3);
   }
   if (projData.debug_show_frequency_plan) frequencyPlan.print();
   double lastFrequency=0;

   // set up pmesh when not using adaptive mesh refinement
   if (! frequencyPlan.is_refining()) pmesh=new ParMesh(PETSC_COMM_WORLD, mesh);

   // loop over frequencies

   FrequencyPlanPoint *frequencyPlanPoint;
   double frequency=-1;
   bool refineMesh=false;
   bool restartMesh=false;
   bool saveFieldsHeader=true;
   int meshSize=0;
   while ((frequencyPlanPoint=frequencyPlan.get_frequency(projData.refinement_frequency,&frequency,&refineMesh,&restartMesh,&meshSize))) {

      checkForAbort();
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"*******************************************************************************************************************************************************\n");
      prefix(); PetscPrintf(PETSC_COMM_WORLD," Frequency: %.15g\n",frequency);
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"*******************************************************************************************************************************************************\n");

      double ko=2*M_PI*frequency*sqrt(4.0e-7*M_PI*eps0);

      if (lastFrequency == 0) lastFrequency=frequency;

      // set up pmesh when using adaptive mesh refinement
      if (refineMesh && restartMesh) {
         if (pmesh != NULL) delete pmesh;
         pmesh=new ParMesh(PETSC_COMM_WORLD,mesh);
         boundaryDatabase.resetElementNumbers();
      }

      if (refineMesh) {
         if (restartMesh) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Refining mesh starting with the initial mesh.\n");}
         else {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Refining mesh starting with the last mesh.\n");}
      }

      if (! pmesh) {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ASSERT: pmesh is not defined.\n");
         signalFinished(1); 
         exit_job_on_error (job_start_time,lockfile,true,3);
      }

      // create frequency-dependent material constants for integration across the finite-element space

      checkForAbort();
      int j=0;
      while (j < pmesh->attributes.Max()) {
         Material *useMaterial=materialDatabase.get(meshMaterials.get_name(meshMaterials.get_index(j)));

         if (useMaterial != NULL) {

            // permittivity
            complex<double> e=useMaterial->get_eps(projData.solution_temperature,frequency,materialDatabase.get_tol(),materialDatabase.get_indent());
            if (e == complex<double>(-DBL_MAX,0)) {
               signalFinished(1); 
               exit_job_on_error (job_start_time,lockfile,true,3);
            }

            Negko2ReRelativePermittivity[j]=-ko*ko*real(e)/eps0;
            Negko2ImRelativePermittivity[j]=-ko*ko*imag(e)/eps0;

            er[j]=real(e)/eps0;

            ReInvOmegaEr[j]=real(1/(2*M_PI*frequency*e));
            ImInvOmegaEr[j]=imag(1/(2*M_PI*frequency*e));

            // permeability
            double mu=useMaterial->get_mu(projData.solution_temperature,frequency,materialDatabase.get_tol(),materialDatabase.get_indent());
            if (mu == -DBL_MAX) {
               signalFinished(1); 
               exit_job_on_error (job_start_time,lockfile,true,3);
            }

            InvMur[j]=1.0/(mu/(4e-7*M_PI));
            InvOmegaMu[j]=1.0/(2*M_PI*frequency*mu);    // 1/(w*permeability)

            mur[j]=mu/(4e-7*M_PI);

         } else {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR3013: Material \"%s\" for region %d is not present in the material database.\n",
                                         meshMaterials.get_name(j).c_str(),j+1);
            signalFinished(1); 
            exit_job_on_error (job_start_time,lockfile,true,3);
         }

         j++;
      }

      PWConstCoefficient neg_ko2_Re_er(Negko2ReRelativePermittivity);
      PWConstCoefficient neg_ko2_Im_er(Negko2ImRelativePermittivity);
      PWConstCoefficient Inv_mur(InvMur);
      PWConstCoefficient Inv_w_mu(InvOmegaMu);
      PWConstCoefficient ReInv_w_er(ReInvOmegaEr);
      PWConstCoefficient ImInv_w_er(ImInvOmegaEr);

      // solve 

      int iteration=resultDatabase.get_lastIteration(frequency);
      bool iterate=true;
      while (iterate) {

         checkForAbort();
         iterate=refineMesh;
 
         if (iterate) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Iteration %d ...\n",iteration+1);}
         else         {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Using existing mesh ...\n");}

         chrono::steady_clock::time_point fem_setup_start_time=chrono::steady_clock::now();

         if (print_mesh_quality_message (pmesh,&projData)) {
            signalFinished(1); 
            exit_job_on_error (job_start_time,lockfile,true,3);
         }
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      mesh size: %d\n",getGlobalNE(pmesh));

         double shortestPerWavelength=-1;
         double longestPerWavelength=-1;
         get_edgeLengthsPerWavelength(pmesh,frequency,er,mur,&shortestPerWavelength,&longestPerWavelength);
         double global_shortestPerWavelength,global_longestPerWavelength;
         MPI_Allreduce (&shortestPerWavelength,&global_shortestPerWavelength,1,MPI_DOUBLE,MPI_MIN,PETSC_COMM_WORLD);
         MPI_Allreduce (&longestPerWavelength,&global_longestPerWavelength,1,MPI_DOUBLE,MPI_MAX,PETSC_COMM_WORLD);
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      mesh edge length/wavelength in element: shortest=%g longest=%g\n",
                                                global_shortestPerWavelength,global_longestPerWavelength);

         // solve the 2D ports
         checkForAbort();
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      solving 2D ports ...\n");
         if (boundaryDatabase.solve2Dports(pmesh,&parSubMeshesPort,&projData,frequency,&meshMaterials,&gammaDatabase)) {
            signalFinished(1); 
            exit_job_on_error (job_start_time,lockfile,true,3);
         }

         // save the propagation constant to use as an initial guess in OpenParEM2D
         boundaryDatabase.populateGamma(frequency,&gammaDatabase);

         checkForAbort();
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      building finite element spaces ...\n");
         fem3D *fem=new fem3D();
         fem->set_data(&pmesh,&projData,frequency);
         fem->build_fe_spaces();
         fem->build_portEssTdofLists(&boundaryDatabase);
         boundaryDatabase.buildGrids(fem);
         boundaryDatabase.save2DModalParaView(&parSubMeshesPort,&projData,frequency,false);
         boundaryDatabase.save3DParaView(pmesh,&projData,frequency,false);
         boundaryDatabase.createDrivingSets();
         boundaryDatabase.calculateLineIntegrals(pmesh,fem);
         boundaryDatabase.alignDirections(pmesh,fem);

         chrono::steady_clock::time_point fem_setup_end_time=chrono::steady_clock::now();

         Result *result=new Result();
         result->set("S",frequency,shortestPerWavelength,longestPerWavelength,iteration,pmesh);
         result->set_fem_setup_time(elapsed_time(fem_setup_start_time,fem_setup_end_time));
         resultDatabase.push(result);

         // loop through the driving sets

         int drivingSet=1;
         int SportCount=boundaryDatabase.get_SportCount();
         resultDatabase.set_SportCount(SportCount);
         while (drivingSet <= SportCount) {

            checkForAbort();
            chrono::steady_clock::time_point solve_start_time=chrono::steady_clock::now();

            stringstream setname;
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"      Driving %s %d ...\n",boundaryDatabase.get_drivingSetName().c_str(),drivingSet);

            prefix(); PetscPrintf(PETSC_COMM_WORLD,"         solving E field in 3D volume ...\n");
            if (fem->solve(&boundaryDatabase,&materialDatabase,projData.solution_temperature,
                &neg_ko2_Re_er,&neg_ko2_Im_er,&Inv_mur,&Inv_w_mu,
                drivingSet,true,projData.solution_check_homogeneous,"   ")) {
               signalFinished(1); 
               exit_job_on_error (job_start_time,lockfile,true,3);
            }
            result->set_matrixSize(fem->get_matrixSize());
            result->set_sparseWidth(fem->get_sparseWidth());

            boundaryDatabase.transfer_3Dsolution_3Dgrids_to_2Dgrids(fem);
            boundaryDatabase.save2DSolutionParaView(&parSubMeshesPort,&projData,frequency,drivingSet,false);

            checkForAbort();
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"         post-processing ...\n");
            boundaryDatabase.calculateSplits();
            complex<double> acceptedPower=0;
            if(boundaryDatabase.calculateAcceptedPower(drivingSet,&acceptedPower)) {
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"            ASSERT: failure in calculating accepted power\n");
               signalFinished(1); 
               exit_job_on_error (job_start_time,lockfile,true,3);
            }

            chrono::steady_clock::time_point solve_end_time=chrono::steady_clock::now();
            result->set_solve_time(elapsed_time(solve_start_time,solve_end_time));

            if (iterate) {
               checkForAbort();
               chrono::steady_clock::time_point mesh_error_start_time=chrono::steady_clock::now();
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"         calculating mesh errors ...\n");
               double maxMeshError;
               if (fem->calculateMeshErrors(&projData,&boundaryDatabase,&Inv_mur,&maxMeshError)) {
                  signalFinished(1); 
                  exit_job_on_error (job_start_time,lockfile,true,3);
               }
               result->set_maxAbsoluteError(maxMeshError);
               chrono::steady_clock::time_point mesh_error_end_time=chrono::steady_clock::now();
               result->set_mesh_error_time(elapsed_time(mesh_error_start_time,mesh_error_end_time));
            }

            if (saveFieldsHeader) {fem->saveFieldValuesHeader(&projData); saveFieldsHeader=false;}
            fem->saveFieldValues(&projData,pmesh,iteration,drivingSet);

            checkForAbort();
            chrono::steady_clock::time_point radiation_start_time=chrono::steady_clock::now();
            if (projData.inputAntennaPatternsCount > 0) {
               result->set_hasRadiation(true);
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"         radiation boundary currents ...\n");
               fem->calculateRadiationCurrents(&boundaryDatabase);
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"         radiation patterns ...\n");
               fem->calculateRadiationPatterns(drivingSet,acceptedPower,iteration,&boundaryDatabase,&patternDatabase);
            }
            chrono::steady_clock::time_point radiation_end_time=chrono::steady_clock::now();
            result->set_radiation_time(elapsed_time(radiation_start_time,radiation_end_time));

            drivingSet++;
         }

         // calculate S-parameters
         checkForAbort();
         if(boundaryDatabase.calculateS(result)) {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"            ERROR3189: failed to calculate S-parameters.\n");
            signalFinished(1); 
            exit_job_on_error (job_start_time,lockfile,true,3);
         }

         // force the matrix to be reciprocal
         if (!projData.debug_skip_forced_reciprocity) {
            if (result->forceReciprocal()) cout << "ASSERT: forced reciprocity failed." << endl;
         }

         // S-parameter renormalization
         checkForAbort();
         if (projData.reference_impedance > 0) {
            PetscPrintf (PETSC_COMM_WORLD,"         renormalizing S-parameters ...\n");
            if (boundaryDatabase.has_Ti() && boundaryDatabase.has_Tv()) {
               // If single-ended, then this operation does a renormalization identical to the method in ResultDatabase::renormalize called below.
               // If modal, then this operation converts modal S-parameters to single-ended S-parameters.
               fem->build_Mc_Ms(projData.reference_impedance,&boundaryDatabase,&aggregateList,0);
               if (result->SparameterConversion(&boundaryDatabase,fem->get_Mc(),fem->get_Ms(),fem->get_SportZoList())) {
                  signalFinished(1); 
                  exit_job_on_error (job_start_time,lockfile,true,3);
               }
            } else {
               // Performs renormalization without doing any recombinations of ports.
               if (result->renormalize(projData.reference_impedance)) cout << "ASSERT: renomalization failed." << endl;
            }

            // mixed mode conversion
            if (aggregateList.size() > 0 && !projData.debug_skip_mixed_conversion) {
               PetscPrintf (PETSC_COMM_WORLD,"         mixed-mode conversion on S-parameters ...\n");
               fem->build_Mc_Ms(projData.reference_impedance,&boundaryDatabase,&aggregateList,1);
               if (result->SparameterConversion(&boundaryDatabase,fem->get_Mc(),fem->get_Ms(),fem->get_SportZoList())) {
                  signalFinished(1); 
                  exit_job_on_error (job_start_time,lockfile,true,3);
               }
            }
         }

         if (iterate) {
            checkForAbort();
            chrono::steady_clock::time_point refine_start_time=chrono::steady_clock::now();

            // mark as having iterations
            result->set_isRefined();

            // save the relative error
            double maxRelativeError=resultDatabase.calculate_maxRelativeError(&projData,frequency,iteration+1);
            result->set_maxRelativeError(maxRelativeError);

            // save the absolute error
            double maxAbsoluteError=resultDatabase.calculate_maxAbsoluteError(&projData,frequency,iteration+1);
            result->set_maxAbsoluteError(maxAbsoluteError);

            // check if converged - preliminary (can be over-ridden)
            int isConverged=is_converged(&projData,maxRelativeError,maxAbsoluteError);

            // check for minimum iterations
            if (iteration < projData.refinement_iteration_min-1) {isConverged=0;}

            // save the convergence status
            result->set_isConverged(isConverged);

            // check for convergence
            if (resultDatabase.isSequentialConverged(&projData,frequency)) iterate=false;

            // check for maximum iterations
            if (iteration == projData.refinement_iteration_max-1) iterate=false;

            // refine
            if (iterate) {
               checkForAbort();
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"         refining mesh ...\n");
               fem->refineMesh();

               if (projData.mesh_save_refined) {
                  prefix(); PetscPrintf(PETSC_COMM_WORLD,"         saving refined mesh ...\n");
                  if (saveSerialMesh(&projData,&meshMaterials,pmesh)) {
                     signalFinished(1); 
                     exit_job_on_error (job_start_time,lockfile,true,3);
                  }
               }
            }

            chrono::steady_clock::time_point refine_end_time=chrono::steady_clock::now();
            resultDatabase.set_refine_time(elapsed_time(refine_start_time,refine_end_time),frequency,iteration+1);
         }

         checkForAbort();
         resultDatabase.save(&projData);
         resultDatabase.saveFormatted(&projData);
         resultDatabase.saveCSV (&projData,&boundaryDatabase,&aggregateList,true);
         resultDatabase.saveTouchstone (&projData,&boundaryDatabase,&aggregateList);

         // calculate antenna metrics
         checkForAbort();
         patternDatabase.calculateIsotropicGain(frequency,iteration);
         patternDatabase.calculateDirectivity(frequency,iteration);
         patternDatabase.calculateRadiationEfficiency(frequency,iteration);

         checkForAbort();
         patternDatabase.saveCSV(&projData,resultDatabase.get_unique_frequencies(),SportCount,true);
         patternDatabase.saveParaView(&projData,frequency,iteration);
         patternDatabase.save(&projData);

         // clean up
         delete fem; fem=nullptr;
         boundaryDatabase.reset();

         // for benchmarking
         //chrono::steady_clock::time_point iteration_end_time=chrono::steady_clock::now();
         //if (rank == 0) cout << "CUMMULATIVETIME," << iteration+1 << "," << elapsed_time(job_start_time,iteration_end_time) << endl;

         ++iteration;

         // check for signaled stop
         gracefulExit=checkForStop();
         if (gracefulExit) break;
      }

      // keep track of mesh sizes to check whether a frequency needs to be recalculated due to refinement at another frequency
      meshSize=getGlobalNE(pmesh);
      frequencyPlanPoint->set_meshSize(meshSize);

      lastFrequency=frequency;
      if (gracefulExit) break;
   }

   // save the results as test cases
   checkForAbort();
   if (projData.test_create_cases) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"Generating test cases ...\n");
      int casenumber=0;

      stringstream ssTests;
      ssTests << projData.project_name << "_prototype_test_cases.csv";

      resultDatabase.save_as_test(ssTests.str(),&projData,&casenumber);
      patternDatabase.save_as_test(ssTests.str(),&projData,resultDatabase.get_SportCount(),&casenumber);
   }

   // print convergence status
   checkForAbort();
   if (resultDatabase.hasRefinement()) {
      if (resultDatabase.isAllConverged()) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"Converged\n");}
      else {prefix(); PetscPrintf(PETSC_COMM_WORLD,"NOT CONVERGED\n");}
   }

   if (gracefulExit) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"Job Stopped\n");}
   else {prefix(); PetscPrintf(PETSC_COMM_WORLD,"Job Complete\n");}

   if (rank == 0) {
      stringstream ss;
      ss << "temp_" << projData.project_name;
      if (! projData.debug_tempfiles_keep && std::filesystem::exists(ss.str().c_str())) {
        std::filesystem::remove_all(ss.str().c_str());
      }
   }

   checkForAbort();
   write_attributes (baseName,pmesh);
   delete pmesh;

   chrono::steady_clock::time_point job_end_time=chrono::steady_clock::now();
   resultDatabase.set_solve_time(elapsed_time(job_start_time,job_end_time));
   checkForAbort();
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"Elapsed time: %g s\n",resultDatabase.get_solve_time());

   resultDatabase.save(&projData);
   free_project (&projData);
   //show_memory (projData.debug_show_memory, "");

   PetscSynchronizedFlush(PETSC_COMM_WORLD,PETSC_STDOUT);
   MPI_Barrier(PETSC_COMM_WORLD);

   remove_lock_file(lockfile);

   if (parent != MPI_COMM_NULL) {

      if (rank == 0) {
         // send signal that the simulation is finished
         int signal;
         MPI_Send(&signal,1,MPI_INT,0,310000,parent);

         // send status signal
         int retval=0;
         MPI_Send(&retval,1,MPI_INT,0,320000,parent);

         // GUI must unblock these two signals
         MPI_Wait(&stopRequest,MPI_STATUS_IGNORE);
         MPI_Wait(&abortRequest,MPI_STATUS_IGNORE);

         MPI_Request_free(&stopRequest);
         MPI_Request_free(&abortRequest);
      }

      MPI_Comm_disconnect(&parent);
   }

   MPI_Barrier(PETSC_COMM_WORLD);
   PetscFinalize();

   return 0;
}

