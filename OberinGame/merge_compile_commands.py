#!/usr/bin/env python3
"""
Merge all compile_commands.json files from external libraries into one unified file.
This enables language servers to have complete type resolution across the entire dependency chain.
"""

import json
import os
import sys
import glob
from pathlib import Path

# Fix Windows console encoding to support Unicode emojis
if sys.platform == 'win32':
    import io
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8', errors='replace')
    sys.stderr = io.TextIOWrapper(sys.stderr.buffer, encoding='utf-8', errors='replace')

def find_compile_commands_files(build_base_dir):
    """Find all compile_commands.json files in the build directory."""
    compile_commands_files = []
    
    # Main project compile commands
    main_file = os.path.join(build_base_dir, "compile_commands.json")
    if os.path.exists(main_file):
        compile_commands_files.append(("Main Project (including Dear ImGui)", main_file))
    
    # External library compile commands
    external_pattern = os.path.join(build_base_dir, "external", "*", "src", "*-build", "compile_commands.json")
    for file_path in glob.glob(external_pattern):
        # Extract library name from path
        path_parts = Path(file_path).parts
        if len(path_parts) >= 4:
            lib_name = path_parts[-4]  # e.g., "SDL3_Debug", "POMME_Release"
            compile_commands_files.append((lib_name, file_path))
    
    return compile_commands_files

def load_compile_commands(file_path):
    """Load and parse a compile_commands.json file."""
    try:
        with open(file_path, 'r') as f:
            return json.load(f)
    except Exception as e:
        print(f"Warning: Failed to load {file_path}: {e}")
        return []

def merge_compile_commands(project_root, build_base_dir=None):
    """Merge all compile_commands.json files into one unified file."""

    # Find build directory (or use the explicit one provided by CMake).
    if build_base_dir:
        build_base_dir = os.path.abspath(build_base_dir)
    else:
        build_dirs = sorted(glob.glob(os.path.join(project_root, "build", "build_*")))
        if not build_dirs:
            print("No build directory found. Run cmake --preset first.")
            return False
        build_base_dir = build_dirs[0]  # Fallback for direct local script invocation.

    if not os.path.isdir(build_base_dir):
        print(f"Build directory does not exist: {build_base_dir}")
        return False

    print(f"Using build directory: {build_base_dir}")
    
    # Find all compile_commands.json files
    compile_commands_files = find_compile_commands_files(build_base_dir)
    
    if not compile_commands_files:
        print("No compile_commands.json files found (expected for Xcode builds).")
        return True  # Not an error - Xcode doesn't generate compile_commands.json
    
    print(f"Found {len(compile_commands_files)} compile_commands.json files:")
    for name, path in compile_commands_files:
        print(f"  - {name}: {os.path.relpath(path, project_root)}")
    
    # Merge all compile commands
    merged_commands = []
    total_entries = 0
    
    for lib_name, file_path in compile_commands_files:
        commands = load_compile_commands(file_path)
        if commands:
            merged_commands.extend(commands)
            total_entries += len(commands)
            print(f"  + {lib_name}: {len(commands)} compile commands")
        else:
            print(f"  - {lib_name}: No valid compile commands")
    
    # Write unified compile_commands.json
    output_file = os.path.join(project_root, "compile_commands.json")
    try:
        with open(output_file, 'w') as f:
            json.dump(merged_commands, f, indent=2)
        
        print(f"\nSuccessfully created unified compile_commands.json with {total_entries} entries")
        print(f"   Location: {output_file}")
        print(f"   Size: {os.path.getsize(output_file) / 1024:.1f} KB")
        
        # Show sample of what's included
        if merged_commands:
            print("\n📁 Sample of included files:")
            sample_files = set()
            for cmd in merged_commands[:10]:  # Show first 10 files
                if 'file' in cmd:
                    file_path = cmd['file']
                    # Show relative path from project root if possible
                    if project_root in file_path:
                        rel_path = os.path.relpath(file_path, project_root)
                    else:
                        rel_path = file_path
                    sample_files.add(rel_path)
            
            for file_path in sorted(list(sample_files)):
                print(f"   - {file_path}")
            
            if total_entries > 10:
                print(f"   ... and {total_entries - 10} more files")
        
        return True
        
    except Exception as e:
        print(f"❌ Failed to write unified compile_commands.json: {e}")
        return False

def main():
    """Main entry point."""
    # Get project root directory
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = script_dir  # Script is in project root
    
    print("Merging compile_commands.json files for language server support...")

    build_base_dir = sys.argv[1] if len(sys.argv) > 1 else None
    success = merge_compile_commands(project_root, build_base_dir)
    
    if success:
        print("\nLanguage server setup complete!")
        print("   Your IDE/AI tools can now resolve types across all external libraries:")
        print("   - SDL3 graphics functions and types")
        print("   - POMME Mac Classic API compatibility layer") 
        print("   - OpenPlay networking framework")
        print("   - SDL3_TTF font rendering")
        print("   - libtiff image processing")
        print("   - Dear ImGui UI framework")
        print("   - Main project source code")
        sys.exit(0)
    else:
        print("\n❌ Failed to create unified compile_commands.json")
        sys.exit(1)

if __name__ == "__main__":
    main()
