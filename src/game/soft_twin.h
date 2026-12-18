// Windows with no GPU driver (Basic Display Adapter, virtual machines, a fresh install) has no OpenGL:
// the OpenGL MicroRPG.exe then starts MicroRPG-software.exe from its folder (Raylib's software renderer)
// with the same arguments. port: Godot 6.8.0 fell back to ANGLE (Direct3D) by itself.
#pragma once

// the twin's exit code, or -1 when there is no twin (not Windows, the software build itself, missing file)
int run_software_twin(int argc, char** argv);
