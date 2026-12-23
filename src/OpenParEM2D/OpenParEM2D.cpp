////////////////////////////////////////////////////////////////////////////////
//                                                                            //
//    OpenParEM2D - A fullwave 2D electromagnetic simulator.                  //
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

// Run:          mpirun -np N OpenParEM2D project.proj
//               mpirun -np N --quiet OpenParEM2D project.proj
//
// Description:  This code solves Maxwell's equations in 2D for waveguide/transmission line 
//               eigenvalue/eigenvector pairs for the propagating modes.
//
//               The code is an implementation of the formulation in the paper:
//                   Lee, Jin-Fa, "Finite Element Analysis of Lossy Dielectric Waveguides,"
//                   IEEE Trans. Microwave Theory Techniques, vol. 42, no. 6, June 1994, pp. 1025-1031.
//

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
#include <csignal>
#include "modes.hpp"
#include "results.hpp"
#include "convergence.hpp"
#include "fem2D.hpp"
#include "project.h"
#include "fieldPoints.hpp"
#include "jobrelated.hpp"
#include "frequencyPlan.hpp"
#include "petscErrorHandler.hpp"
#include "license.hpp"
#include "commandLine.hpp"

using namespace std;
using namespace mfem;

int version_major=2;
int version_minor=3;
int version_patch=0;

extern "C" int eigensolve (struct projectData *, int, double, int, int, PetscInt *, int, PetscInt *, double **, double **, int *);
extern "C" void init_project (struct projectData *);
extern "C" int load_project_file(const char*, projectData*, const char*);
extern "C" void print_project (struct projectData *, struct projectData *, const char *indent);
extern "C" void free_project(projectData*);
extern "C" void matrixTest();
extern "C" void colMajorTest();
extern "C" char* get_project_name (const char *);
extern "C" int is_modal_impedance (char *);
extern "C" void prefix ();
extern "C" char* get_prefix_text ();
extern "C" void set_prefix_text (char *);

// globals to work with signal handlers
char *lockfile;
std::filesystem::path currentPath;
MPI_Request request;    // to align with how things are done in OpenParEM3D

void help () {
   PetscPrintf(PETSC_COMM_WORLD,"usage: OpenParEM2D [--help] filename [logfile]\n");
   PetscPrintf(PETSC_COMM_WORLD,"       --help      : Print this help text; can also use -h, --h, and -help\n");
   PetscPrintf(PETSC_COMM_WORLD,"       filename    : Filename of an OpenParEM setup file.\n");
   PetscPrintf(PETSC_COMM_WORLD,"       logfile     : Output is redirected to the given file.  Note that the file is appended.\n");
   PetscPrintf(PETSC_COMM_WORLD,"\nOpenParEM2D is a full-wave 2D electromagnetic solver.\n");
   PetscPrintf(PETSC_COMM_WORLD,"Version %d.%d.%d\n",version_major,version_minor,version_patch);

   // get the MPI version
   char version_string[MPI_MAX_LIBRARY_VERSION_STRING];
   int resultlen;
   MPI_Get_library_version(version_string, &resultlen);
   PetscPrintf(PETSC_COMM_WORLD,"%s\n",version_string);
}

// load the mesh - either serial or parallel
bool load_mesh (struct projectData *projData, Mesh **mesh, ParMesh **pmesh, MeshMaterialList **meshMaterials, int *dim)
{
   PetscMPIInt size,rank;
   MPI_Comm_size(PETSC_COMM_WORLD, &size);
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   bool foundSerialMesh=false;
   bool foundParallelMesh=false;

   // look for serial mesh
   if (std::filesystem::exists(projData->mesh_file)) {
      foundSerialMesh=true;
      ifstream meshFile;
      meshFile.open(projData->mesh_file);
      if (meshFile.is_open()) {
         *mesh=new Mesh;
         (*mesh)->Load(meshFile, 1, projData->mesh_enable_refine);
         meshFile.close();
         reset_attributes (*mesh,*pmesh,*meshMaterials);
      } else {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2206: Failed to open mesh file \"%s\" for reading.\n",projData->mesh_file);
         return true;
      }
      *dim=(*mesh)->Dimension();

      int i=0;
      while (i < projData->mesh_uniform_refinement_count) {
         (*mesh)->UniformRefinement();
         i++;
      }
   }

   // look for parallel mesh

   int mesh_count=0;
   while (true) {
      stringstream ss;
      ss << projData->mesh_file << "." << setfill('0') << setw(6) << mesh_count;
      if (!std::filesystem::exists(ss.str().c_str())) break;
      ss.str("");
      ss.clear();
      mesh_count++;
   }

   if (mesh_count > 0) {
      if (mesh_count == size) foundParallelMesh=true;
      else {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2207: Improperly sized parallel mesh found.\n");
         return true;
      }
   }

   if (foundParallelMesh) {
      stringstream ssName;
      ssName << projData->mesh_file << ".";

      string fname(MakeParFilename(ssName.str(),rank));
      ifstream ifs(fname);
      if (ifs.is_open()) {
         *pmesh=new ParMesh(PETSC_COMM_WORLD,ifs,projData->mesh_enable_refine);
         ifs.close();
         reset_attributes (*mesh,*pmesh,*meshMaterials);
      } else {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2208: Failed to open mesh file \"%s\" for reading.\n",fname.c_str());
         return true;
      }

      int i=0;
      while (i < projData->mesh_uniform_refinement_count) {
         (*pmesh)->UniformRefinement();
         i++;
      }
      *dim=(*pmesh)->Dimension();
   }

   // final check for valid mesh
   if (!foundSerialMesh && !foundParallelMesh) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2209: Missing valid mesh file.\n");
      return true;
   }

   // if both meshes are present, prefer pmesh over mesh for now
   if (*mesh && *pmesh) {delete *mesh; *mesh=nullptr;}

   return false;
}

//void process_mem_usage(double& vm_usage, double& resident_set)
//{
//    vm_usage     = 0.0;
//    resident_set = 0.0;
//
//    // the two fields we want
//    unsigned long vsize;
//    long rss;
//    {
//        std::string ignore;
//        std::ifstream ifs("/proc/self/stat", std::ios_base::in);
//        ifs >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore
//                >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore >> ignore
//                >> ignore >> ignore >> vsize >> rss;
//    }
//
//    long page_size_kb = sysconf(_SC_PAGE_SIZE) / 1024; // in case x86-64 is configured to use 2MB pages
//    vm_usage = vsize / 1024.0;
//    resident_set = rss * page_size_kb;
//}

void printSummary(double frequency, ResultDatabase *resultDatabase, int iteration)
{
   double NpTodB=20*log10(exp(1));
   double eps0=8.8541878176e-12;
   double ko=2*M_PI*frequency*sqrt(4.0e-7*M_PI*eps0);

   Result *result=resultDatabase->get_Result(frequency,iteration);

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"      Results:\n");
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"         -------------------------------------------------------------------------------------------------------------------------\n");
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"          mode     frequency           er,eff       alpha,dB/m  beta/1000,rad/m          beta/ko         Zo(real)         Zo(imag)\n");
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"         -------------------------------------------------------------------------------------------------------------------------\n");

   size_t mode=0;
   while (mode < result->get_modeCount()) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"      %5ld",mode+1);
      PetscPrintf(PETSC_COMM_WORLD,"%17.8g",frequency);

      PetscPrintf(PETSC_COMM_WORLD,"%17.8g",pow(imag(result->get_gamma(mode))/ko,2));
      PetscPrintf(PETSC_COMM_WORLD,"%17.8g",real(result->get_gamma(mode))*NpTodB+result->get_alpha_perturbation(mode)/real(result->get_Pz(mode))/2*NpTodB);
      PetscPrintf(PETSC_COMM_WORLD,"%17.8g",imag(result->get_gamma(mode))/1000);
      PetscPrintf(PETSC_COMM_WORLD,"%17.8g",imag(result->get_gamma(mode))/ko);

      if (real(result->get_Z(mode)) != DBL_MAX) PetscPrintf(PETSC_COMM_WORLD,"%17.8g",real(result->get_Z(mode)));
      else PetscPrintf(PETSC_COMM_WORLD,"                 ");

      if (imag(result->get_Z(mode)) != DBL_MAX) PetscPrintf(PETSC_COMM_WORLD,"%17.8g",imag(result->get_Z(mode)));
      else PetscPrintf(PETSC_COMM_WORLD,"                 ");

      PetscPrintf(PETSC_COMM_WORLD,"\n");

      mode++;
   }

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"         -------------------------------------------------------------------------------------------------------------------------\n");

   return;
}

//void show_memory (int show, string space)
//{
//   double vm_usage, resident_set;
//
//   if (show) {
//      process_mem_usage(vm_usage, resident_set);
//      prefix(); PetscPrintf(PETSC_COMM_WORLD,"%smemory (kB): %g  page size (kB): %g\n",space.c_str(),vm_usage,resident_set);
//   }
//}

void signalFinished (int status)
{
   PetscMPIInt rank;
   MPI_Comm_rank(PETSC_COMM_WORLD,&rank);

   MPI_Comm parent;
   MPI_Comm_get_parent(&parent);

   MPI_Barrier(PETSC_COMM_WORLD);

   if (parent != MPI_COMM_NULL) {
      PetscSynchronizedFlush(parent,PETSC_STDOUT);

      // send signal that the simulation is finished
      //std::cout << "OpenParEM2D send 100000" << std::endl; std::cout.flush();
      MPI_Send(&status,1,MPI_INT,rank,100000,parent);

      // OpenParEM3D must unblock this signal
      if (rank == 0) {
         //std::cout << "OpenParEM2D wait 200000" << std::endl; std::cout.flush();
         MPI_Wait(&request,MPI_STATUS_IGNORE);
         //std::cout << "OpenParEM2D free request" << std::endl; std::cout.flush();
         MPI_Request_free(&request);
      }
   }
   //std::cout << "OpenParEM2D return signalFinished" << std::endl; std::cout.flush();
}

void load_project_file (const char *projFile, struct projectData *defaultData, struct projectData *projData, char *lockfile, chrono::steady_clock::time_point job_start_time)
{
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"   loading project file \"%s\"\n",projFile);

   init_project (defaultData);
   init_project (projData);

   if (load_project_file (projFile,projData,"   ")) {
      if (projData->debug_show_project) {print_project (projData,defaultData,"      ");}
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (projData->debug_show_project) {print_project (projData,defaultData,"      ");}
}

void delete_stale_files (const char *baseName)
{
   PetscMPIInt rank;
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   if (rank == 0) {
      delete_file(baseName,"temp_","");
      delete_file(baseName,"ParaView_","");
      delete_file(baseName,"","_results.csv");
      delete_file(baseName,"","_fields.csv");
      delete_file(baseName,"","_prototype_test_cases.csv");
      delete_file(baseName,"","_test_prototype_test_cases.csv");
   }
   MPI_Barrier(PETSC_COMM_WORLD);
}

char* create_temp_directory (struct projectData *projData, chrono::steady_clock::time_point job_start_time, char *lockfile)
{
   PetscMPIInt rank;
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   stringstream ss;
   ss << "temp_" << projData->project_name;

   char *tempdir;
   tempdir=(char *) malloc((strlen(ss.str().c_str())+1)*sizeof(char));
   sprintf (tempdir,"%s",ss.str().c_str());

   int is_created=1;
   if (rank == 0) {
      if (! std::filesystem::create_directory(tempdir)) {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2210: Failed to create results directory \"%s\".\n",tempdir);
         is_created=0;
      }
   }

   MPI_Bcast(&is_created,1,MPI_INT,0,PETSC_COMM_WORLD);
   if (! is_created) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }

   return tempdir;
}

void clearLists (double **alphaList, double **betaList, int size)
{
   if (*alphaList == nullptr) return;
   if (*betaList == nullptr) return;

   int i=0;
   while (i < size) {
      (*alphaList)[i]=0;
      (*betaList)[i]=0;
      i++;
   }
}

void resetLists (double **alphaList, double **betaList, int size, double initial_alpha, double initial_beta)
{
   if (*alphaList == nullptr) return;
   if (*betaList == nullptr) return;

   clearLists(alphaList,betaList,size);
   if (size > 0) {
      (*alphaList)[0]=initial_alpha;
      (*betaList)[0]=initial_beta;
   }
}

PetscErrorCode petscErrorHandler (MPI_Comm comm, int line, const char *file, const char *func,
                                  PetscErrorCode n, PetscErrorType p, const char *mess, void *ctx)
{
    // 55 PETSc out of memory
    // 76 MUMPS out of memory

    // out of memory
    if (n == 55 || n == 76) {
       //prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2252: Out of memory. %s bytes.\n",mess);
       prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2280: Out of memory.\n");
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
   char* prefix_text;
   bool gracefulExit=false;
   struct projectData projData,defaultData;
   BoundaryDatabase boundaryDatabase;
   BorderDatabase borderDatabase;
   ResultDatabase resultDatabase;
   ConvergenceDatabase *convergenceDatabase;
   FieldPointDatabase fieldPointDatabase;
   FrequencyPlan frequencyPlan;
   MeshMaterialList meshMaterials;
   MaterialDatabase localMaterialDatabase;
   MaterialDatabase materialDatabase;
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
   SlepcInitializeNoArguments();

   PetscMPIInt size,rank;
   MPI_Comm_size(PETSC_COMM_WORLD, &size);
   MPI_Comm_rank(PETSC_COMM_WORLD, &rank);

   MPI_Comm parent;
   MPI_Comm_get_parent (&parent);

   MPI_Barrier(PETSC_COMM_WORLD);

   // look for a stop signal
   int signal;
   if (parent != MPI_COMM_NULL && rank == 0) {
      MPI_Irecv(&signal,1,MPI_INT,0,200000,parent,&request);
   }

   // set the indent characters
   prefix_text=(char *)malloc(256*sizeof(char));
   if (parent == MPI_COMM_NULL) snprintf(prefix_text,256,"%s","");
   else snprintf(prefix_text,256,"%s","         | ");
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
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2277: Failed to change to the working directory \"%s\".\n",workingDir);
            signalFinished(1);
            exit_job_on_error (job_start_time,lockfile,true,2);
         }
         free(workingDir);
      }
   }

   // trap PETSc errors to enable graceful exit, primarily for out-of-memory errors
   struct applicationContext appCtx;
   PetscPushErrorHandler(petscErrorHandler, NULL);

   // MFEM error handling supporting try/catch
   mfem::ErrorAction(mfem::MFEM_ERROR_THROW);

   // parse inputs
   if (commandLine.parse()) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2000: Command line is incorrectly formatted.\n");
      help();
      PetscFinalize();
      exit(1);
   }
   //commandLine.print();

   // help
   if (commandLine.help()) {
      help();
      SlepcFinalize();
      exit(0);
   }

   // no batch mode (it already is batch)
   if (commandLine.batch()) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2001: The --batch command line switch is not valid.\n");
      PetscFinalize();
      exit(1);
   }

   // valid input file
   if (!commandLine.is_OpenParEM2D_project()) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2001: The supplied project file is not the correct format.\n");
      PetscFinalize();
      exit(1);
   }

   // log file - redirect stdout if a log name is provided
   if (commandLine.has_logFilename()) {
      std::ios_base::sync_with_stdio(true);
      std::FILE* stream=std::freopen(commandLine.get_logFilename().c_str(),"a",stdout);  // append
      if (stream == nullptr) {
         if (rank == 0) {
            std::cout << "ERROR2000: Failed to redirect stdout to log file \"" << commandLine.get_logFilename() << "\"." << std::endl;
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
   print_copyright_notice ("OpenParEM2D",version_major,version_minor,version_patch);
   lockfile=create_lock_file(baseName);

   appCtx.job_start_time=job_start_time;
   appCtx.lockfile=lockfile;
   appCtx.prefix_text=strdup(get_prefix_text());
   appCtx.tool=2; // for OpenParEM2D

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"Setting up ...\n");

   // project
   load_project_file(projFile,&defaultData,&projData,lockfile,job_start_time);
   projData.version_major=version_major;
   projData.version_minor=version_minor;
   projData.version_patch=version_patch;
   delete_stale_files(baseName);
   char *tempdir=create_temp_directory(&projData,job_start_time,lockfile);
   if (projData.output_show_license) {
      print_license();
      signalFinished(0);
      exit_job (job_start_time,lockfile,true,2);
   }
   //show_memory (projData.debug_show_memory, "   "); 

   // materials
   if (materialDatabase.load_materials(projData.materials_global_path,projData.materials_global_name,
                                       projData.materials_local_path,projData.materials_local_name,
                                       projData.materials_check_limits)) {

      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (projData.debug_show_materials) {materialDatabase.print("   ");}

   //show_memory (projData.debug_show_memory, "   ");

   // get the boundary database indicating impedance integration paths and boundary conditions
   if (boundaryDatabase.load(projData.mode_definition_file,projData.solution_check_closed_loop)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (projData.debug_show_mode_definitions) boundaryDatabase.print();

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"   loading mesh and assigning materials ...\n");
   if (!projData.materials_check_limits) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"    Skipping limit checks on material values\n");
   }

   // get the mapping from the region number to the material name
   if (meshMaterials.load(projData.mesh_file,2)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   //meshMaterials.print();

   // load the mesh - either serial or parallel 
   int dim;
   Mesh *mesh=nullptr;
   ParMesh *pmesh=nullptr;
   MeshMaterialList *p=&meshMaterials;
   if (load_mesh (&projData,&mesh,&pmesh,&p,&dim)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (! (dim == 2)) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2211: Mesh must be 2-dimensional.\n");
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }

   // check field points paths for scale
   if (check_field_points (projFile,mesh,pmesh,projData.fem_order,2,
                           projData.field_points_count,projData.field_points_x,projData.field_points_y,nullptr)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (boundaryDatabase.check_scale(mesh,pmesh,projData.fem_order)) {
      signalFinished(1);
      exit_job_on_error (job_start_time,lockfile,true,2);
   }

   // mark the boundaries
   boundaryDatabase.mark_boundaries (mesh,pmesh,&borderDatabase);
   if (pmesh) {
      borderDatabase.merge(); // local->global
      borderDatabase.reassign_mesh_attributes(pmesh);
   }
   if (mesh) mesh->SetAttributes();    // recalulates the support data structures
   if (pmesh) pmesh->SetAttributes();

   // copy the pmesh for simulations requiring a restart from the original mesh
   ParMesh *restart_pmesh=nullptr;
   if (pmesh) restart_pmesh=new ParMesh(*pmesh);

   // construct coefficient vectors to hold material properties per FEM element
   int attributes_max=-1;
   if (mesh) attributes_max=mesh->attributes.Max();
   if (pmesh) attributes_max=pmesh->attributes.Max();
   Vector ko2RePermittivity(attributes_max);
   Vector ko2ImPermittivity(attributes_max);
   Vector InvPermeability(attributes_max);  // inverse of the permeability for use in (12)
   Vector InvOmegaMu(attributes_max);
   Vector OmegaMu(attributes_max);
   Vector InvOmegaMuEps(attributes_max);

   // assign materials

   //if (attributes_max != meshMaterials.size()) {
   //   prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2212: Mesh file \"%s\" does not include the correct number of regions for material definitions.\n",projData.mesh_file);
   //   prefix(); PetscPrintf(PETSC_COMM_WORLD,"       The $PhysicalNames block should have %d entries, but %d were found.\n",
   //                                        attributes_max+1,meshMaterials.size()+1);
   //   signalFinished(1);
   //   exit_job_on_error (job_start_time,lockfile,true,2);
   //}

   // create space for alpha and beta solutions, clear, and set initial value (if available)
   int listSize=projData.solution_modes;
   double *alphaList=(double *)malloc (listSize*sizeof(double));
   double *betaList=(double *)malloc (listSize*sizeof(double));
   resetLists(&alphaList,&betaList,listSize,projData.solution_initial_alpha,projData.solution_initial_beta);

   // loop for all frequencies

   //show_memory (projData.debug_show_memory, "");

   // set up the frequency plan
   if (frequencyPlan.assemble(projData.refinement_frequency,projData.inputFrequencyPlansCount,projData.inputFrequencyPlans)) {
      signalFinished(1);
     exit_job_on_error (job_start_time,lockfile,true,2);
   }
   if (projData.debug_show_frequency_plan) frequencyPlan.print();
   double lastFrequency=0;  // for scaling the initial guess

   // set up pmesh when not using adaptive mesh refinement

   if (! frequencyPlan.is_refining() && mesh) {
      pmesh=new ParMesh(MPI_COMM_WORLD,*mesh);
   }

   // loop
   FrequencyPlanPoint *frequencyPlanPoint;
   double frequency=-1;
   bool refineMesh=false;
   bool restartMesh=false;
   int meshSize=0;
   while ((frequencyPlanPoint=frequencyPlan.get_frequency(projData.refinement_frequency,&frequency,&refineMesh,&restartMesh,&meshSize))) {
      prefix(); PetscPrintf(PETSC_COMM_WORLD,"Frequency: %g\n",frequency);

      double ko=2*M_PI*frequency*sqrt(4.0e-7*M_PI*eps0);
      double ko2=pow(ko,2);

      if (lastFrequency == 0) lastFrequency=frequency;

      // set up pmesh when using adaptive mesh refinement
      if (refineMesh && restartMesh) {
         if (!pmesh) delete pmesh;
         if (mesh) pmesh=new ParMesh(MPI_COMM_WORLD,*mesh);
         else pmesh=new ParMesh(*restart_pmesh);

//         // new mesh means that the existing solution is invalid unless an initial guess has been provided
//         if (projData.solution_initial_alpha == 0 && projData.solution_initial_beta == 0) use_initial_guess=0;
      }

      if (refineMesh) {
         if (restartMesh) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Refining mesh starting with the initial mesh.\n");}
         else {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Refining mesh starting with the last mesh.\n");}
      }

      if (!pmesh) {
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2213: Setup is inconsistent leading to undefined internal mesh definition.\n");
         signalFinished(1);
         exit_job_on_error (job_start_time,lockfile,true,2);
      }

      int j=0;
      while (j < pmesh->attributes.Max()) {

         Material *useMaterial=materialDatabase.get(meshMaterials.get_name(meshMaterials.get_index(j)));

         if (useMaterial != nullptr) {

            // permittivity
            complex<double> e=useMaterial->get_eps(projData.solution_temperature,frequency,materialDatabase.get_tol(),materialDatabase.get_indent());
            if (e == complex<double>(-DBL_MAX,0)) {
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }

            ko2RePermittivity[j]=ko2*real(e)/eps0;
            ko2ImPermittivity[j]=ko2*imag(e)/eps0;

            // permeability
            double mu=useMaterial->get_mu(projData.solution_temperature,frequency,materialDatabase.get_tol(),materialDatabase.get_indent());
            if (mu == -DBL_MAX) {
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }

            InvPermeability[j]=1.0/(mu/(4e-7*M_PI));    // 1/relative permeability
            InvOmegaMu[j]=1.0/(2*M_PI*frequency*mu);    // 1/(w*permeability)
            OmegaMu[j]=2*M_PI*frequency*mu;    // w*permeability

            InvOmegaMuEps[j]=1/(2*M_PI*frequency*mu*real(e));

         } else {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2214: Material \"%s\" for region %d is not present in the material database.\n",
                                         meshMaterials.get_name(j).c_str(),j+1);
            signalFinished(1);
            exit_job_on_error (job_start_time,lockfile,true,2);
         }

         j++;
      }

      PWConstCoefficient ko2Re_e(ko2RePermittivity);
      PWConstCoefficient ko2Im_e(ko2ImPermittivity);
      PWConstCoefficient Inv_mu(InvPermeability);
      PWConstCoefficient Inv_w_mu(InvOmegaMu);
      PWConstCoefficient w_mu(OmegaMu);
      PWConstCoefficient Inv_w_mu_e(InvOmegaMuEps);

      //show_memory (projData.debug_show_memory, "   ");

      // set up for convergence testing
      convergenceDatabase=new ConvergenceDatabase();
      convergenceDatabase->initialize(projData.solution_modes,projData.refinement_required_passes,projData.refinement_variable,projData.refinement_tolerance);

      int iteration=0;
      bool iterate=true;
      while (iterate) {
         chrono::steady_clock::time_point solve_start_time=chrono::steady_clock::now();

         if (refineMesh) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Iteration %d ...\n",iteration+1);}
         else {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Using existing mesh ...\n");
            iterate=false;
         }
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      mesh size: %d\n",GetGlobalNE(pmesh));
         //show_memory (projData.debug_show_memory, "      ");

         double h_min,h_max,kappa_min,kappa_max;
         pmesh->GetCharacteristics(h_min, h_max, kappa_min, kappa_max);
         prefix(); PetscPrintf(PETSC_COMM_WORLD,"      mesh worst element aspect ratio: %g",kappa_max);
         if (kappa_max < 5) {PetscPrintf(PETSC_COMM_WORLD," < target: 5\n");}
         else {PetscPrintf(PETSC_COMM_WORLD," > target: 5\n");}

         // initial guess and order ramping order ramping

         // 0 - use no initial guess or order ramping
         // 1 - use prior solution as initial guess with frequency scaling (used in version 2.1 and earlier)
         // 2 - level 1 plus plus order ramping on the first iteration (default)
         // 3 - use order ramping for every solution without using any prior solution

         double initialGuessFactor=2; // tuned by trial-and-error
         bool apply_order_ramping=false;
         int use_initial_guess=0;
         if (projData.solution_initial_guess_level == 0) {
            clearLists(&alphaList,&betaList,listSize);
         } else if (projData.solution_initial_guess_level == 1) {
            if (listSize > 0) {
               if (betaList[0] != 0) use_initial_guess=1;
               if (iteration == 0) betaList[0]*=frequency/lastFrequency*initialGuessFactor;
               else betaList[0]*=initialGuessFactor;
            }
         } else if (projData.solution_initial_guess_level == 2) {
            if (listSize > 0) {
               if (betaList[0] != 0) use_initial_guess=1;
               if (iteration == 0) betaList[0]*=frequency/lastFrequency*initialGuessFactor;
               else betaList[0]*=initialGuessFactor;
            }
            if (iteration == 0) apply_order_ramping=true;
         } else if (projData.solution_initial_guess_level == 3) {
            clearLists(&alphaList,&betaList,listSize);
            apply_order_ramping=true;
         }

         // no point of order ramping for first order elements
         if (projData.fem_order == 1) apply_order_ramping=false;

         // order ramping
         if (apply_order_ramping) {
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"      Using finite element order ramping ...\n");

            int order=1;
            while (order < projData.fem_order) {

               // create the finite element spaces and matrices on the parallel mesh
               bool error=false;
               fem2D *fem=new fem2D(&projData,pmesh,order,frequency,iteration,&ko2Re_e,&ko2Im_e,&Inv_mu,&w_mu,tempdir,&error);
               if (error) {
                  signalFinished(1);
                  exit_job_on_error (job_start_time,lockfile,true,2);
               }

               // solve the eigenvalue problem, Ax=kBx
               int matrixSize=-1;
               PetscInt *ess_tdof_ND=fem->get_ess_tdof_ND(&boundaryDatabase,&borderDatabase);
               PetscInt *ess_tdof_H1=fem->get_ess_tdof_H1(&boundaryDatabase,&borderDatabase);

 
               if (projData.debug_skip_solve) {
                  use_initial_guess=0;
                  listSize=projData.solution_active_mode_count;
                  clearLists(&alphaList,&betaList,listSize);
                  break;
               } else {
                  gracefulExit=eigensolve (&projData,use_initial_guess,frequency,order,
                                           fem->get_ess_tdof_size_ND(),ess_tdof_ND,
                                           fem->get_ess_tdof_size_H1(),ess_tdof_H1,
                                           &alphaList,&betaList,&matrixSize);
                  if (gracefulExit) {  // failed to run
                     signalFinished(1);
                     exit_job_on_error (job_start_time,lockfile,true,2);
                     //use_initial_guess=0;
                     //listSize=projData.solution_active_mode_count;
                     //clearLists(&alphaList,&betaList,listSize);
                     //break;
                  } else {
                     use_initial_guess=1;  // solution is available
                     listSize=projData.solution_active_mode_count;
                     if (listSize > 0) betaList[0]*=initialGuessFactor;
                  }

               }

               delete fem;
               if (ess_tdof_ND) {PetscFree(ess_tdof_ND); ess_tdof_ND=nullptr;}
               if (ess_tdof_H1) {PetscFree(ess_tdof_H1); ess_tdof_H1=nullptr;}

               if (gracefulExit) break;
               order++;
            }
         }
         if (gracefulExit) break;

         // create the finite element spaces and matrices on the parallel mesh
         bool error=false;
         fem2D *fem=new fem2D(&projData,pmesh,projData.fem_order,frequency,iteration,&ko2Re_e,&ko2Im_e,&Inv_mu,&w_mu,tempdir,&error);
         if (error) {
            signalFinished(1);
            exit_job_on_error (job_start_time,lockfile,true,2);
         }
         //fem->dumpDof2DData();

         // solve the eigenvalue problem, Ax=kBx
         int matrixSize=-1;
         PetscInt *ess_tdof_ND=fem->get_ess_tdof_ND(&boundaryDatabase,&borderDatabase);
         PetscInt *ess_tdof_H1=fem->get_ess_tdof_H1(&boundaryDatabase,&borderDatabase);


         if (projData.debug_skip_solve) {
            iterate=false;
         } else {
            gracefulExit=eigensolve (&projData,use_initial_guess,frequency,projData.fem_order,
                                     fem->get_ess_tdof_size_ND(),ess_tdof_ND,
                                     fem->get_ess_tdof_size_H1(),ess_tdof_H1,
                                     &alphaList,&betaList,&matrixSize);
            if (gracefulExit) {
               //break;
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }

            // process the eigenvalue solutions
            fem->set_t_size();
            fem->set_z_size();
            if (fem->buildFields(alphaList,betaList)) {
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }
            fem->sort();
            fem->calculateVandI(&boundaryDatabase,&borderDatabase);
            if (fem->calculateModalVandI()) {
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }
            fem->calculateImpedance(&boundaryDatabase,&borderDatabase);
            if (fem->calculatePerturbationalLoss(&boundaryDatabase,&borderDatabase,&materialDatabase)) {
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }
            fem->calculateFieldPoints(&fieldPointDatabase);
            fem->saveTiTv();
            fem->saveParaView();
            chrono::steady_clock::time_point solve_end_time=chrono::steady_clock::now();
            Result *result=fem->updateResults(&resultDatabase,convergenceDatabase,solve_start_time,solve_end_time);

            chrono::duration<double> elapsed = solve_end_time - solve_start_time;
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"         solve elapsed time: %g s\n",elapsed.count());

            // stop if no solutions were found
            if (projData.solution_active_mode_count == 0) {
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"ERROR2215: Cannot continue.  Modify setup to increase chances of finding a solution.\n");
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"           - check frequency\n");
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"           - check dimensions\n");
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"           - reduce solution.tolerance\n");
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"           - decrease mesh.order\b");
               prefix(); PetscPrintf(PETSC_COMM_WORLD,"           - apply uniform mesh refinement by setting mesh.uniform_refinement.count\n");
               signalFinished(1);
               exit_job_on_error (job_start_time,lockfile,true,2);
            }

            // print a summary to the console
            printSummary(frequency,&resultDatabase,iteration);

            // show convergence
            if (iteration > 0) convergenceDatabase->show_progress();

            if (iteration < projData.refinement_iteration_min-1) convergenceDatabase->set_not_converged();

            if (refineMesh && convergenceDatabase->is_converged()) iterate=false;

            // refine the mesh using all modes
            if (refineMesh && ! convergenceDatabase->is_converged() && projData.solution_active_mode_count > 0) {
               fem->ZZrefineMeshes(convergenceDatabase);
            }

            // write the fields as the initial guess for the next calculation
            if (use_initial_guess) fem->writeInitialGuess();

            prefix(); PetscPrintf(PETSC_COMM_WORLD,"      Finished\n");

            chrono::steady_clock::time_point iteration_end_time=chrono::steady_clock::now();
            elapsed = iteration_end_time - job_start_time;
            prefix(); PetscPrintf(PETSC_COMM_WORLD,"      cummulative elapsed time: %g s\n",elapsed.count());

            result->set_end_refine_time(iteration_end_time);
         }

         listSize=projData.solution_active_mode_count;

         if (ess_tdof_ND) {PetscFree(ess_tdof_ND); ess_tdof_ND=nullptr;}
         if (ess_tdof_H1) {PetscFree(ess_tdof_H1); ess_tdof_H1=nullptr;}

         // update stats with convergence and information
         resultDatabase.update_convergence(frequency,convergenceDatabase->is_converged(),convergenceDatabase->get_last_error());

         // save the results to a results csv file
         if (rank == 0) resultDatabase.save(&projData,baseName);

         delete fem;
         ++iteration;

         if (iteration == projData.refinement_iteration_max) iterate=false;

         // check for signaled stop
         if (parent != MPI_COMM_NULL) {
            if (rank == 0) {
               // look for a non-blocking message to stop
               int test;
               MPI_Test(&request,&test,MPI_STATUS_IGNORE);

               // send a blocking message to the other ranks
               int i=1;
               while (i < size) {
                  MPI_Send(&test,1,MPI_INT,i,200002,PETSC_COMM_WORLD);
                  i++;
               }
               if (test) gracefulExit=true;
            } else {
               int test;
               MPI_Recv(&test,1,MPI_INT,0,200002,PETSC_COMM_WORLD,MPI_STATUS_IGNORE);
               if (test) gracefulExit=true;
            }
         }

         if (gracefulExit) break; 
      }

      if (refineMesh && convergenceDatabase->is_converged()) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   Converged\n");}
      if (refineMesh && ! convergenceDatabase->is_converged()) {prefix(); PetscPrintf(PETSC_COMM_WORLD,"   NOT CONVERGED\n");}

      // keep track of mesh sizes to check whether a frequency needs to be recalculated due to refinement at another frequency
      meshSize=GetGlobalNE(pmesh);
      frequencyPlanPoint->set_meshSize(meshSize);

      delete convergenceDatabase;
      lastFrequency=frequency;
      if (gracefulExit) break;
   }

   // save the results and field point data as test cases
   if (projData.test_create_cases && rank == 0) {
      fieldPointDatabase.normalize();
      fieldPointDatabase.save(&projData,baseName);

      resultDatabase.save_as_test(baseName,projData.project_name);
      fieldPointDatabase.save_as_test(baseName,projData.project_name);
   }

   prefix(); PetscPrintf(PETSC_COMM_WORLD,"Job Complete\n");

   MPI_Barrier(PETSC_COMM_WORLD);
   if (rank == 0) {
      if (! projData.debug_tempfiles_keep && std::filesystem::exists(tempdir)) {
        std::filesystem::remove_all(tempdir);
      }
   }

   if (mesh) delete mesh;
   if (pmesh) delete pmesh;
   if (restart_pmesh) delete restart_pmesh;
   free_project (&projData);
   if (alphaList) free(alphaList);
   if (betaList) free(betaList);

   chrono::steady_clock::time_point job_end_time=chrono::steady_clock::now();
   chrono::duration<double> elapsed = job_end_time - job_start_time;
   prefix(); PetscPrintf(PETSC_COMM_WORLD,"Elapsed time: %g s\n",elapsed.count());

   //show_memory (projData.debug_show_memory, "");

   PetscSynchronizedFlush(PETSC_COMM_WORLD,PETSC_STDOUT);
   MPI_Barrier(PETSC_COMM_WORLD);

   remove_lock_file (lockfile);

   if (parent != MPI_COMM_NULL) {
      PetscSynchronizedFlush(parent,PETSC_STDOUT);
      int retval=0;
      MPI_Send(&retval,1,MPI_INT,rank,100000,parent);

      if (rank == 0) {
         MPI_Wait(&request,MPI_STATUS_IGNORE);
         MPI_Request_free(&request);
      }

      MPI_Comm_disconnect(&parent);
   }

   MPI_Barrier(PETSC_COMM_WORLD);
   SlepcFinalize();

   return 0;
}

