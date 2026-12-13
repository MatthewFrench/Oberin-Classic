#!/bin/bash

# convert-to-appledouble.sh
# Converts Mac files with resource forks to POMME-compatible AppleDouble format
#
# Usage: ./convert-to-appledouble.sh <folder_path>
#
# This script processes all files in the given folder that have macOS resource forks
# and creates corresponding .rsrc files in AppleDouble format that POMME can read.

set -e  # Exit on any error

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Function to print colored output
print_info() { echo -e "${BLUE}INFO:${NC} $1"; }
print_success() { echo -e "${GREEN}SUCCESS:${NC} $1"; }
print_warning() { echo -e "${YELLOW}WARNING:${NC} $1"; }
print_error() { echo -e "${RED}ERROR:${NC} $1"; }

# Function to show usage
show_usage() {
    cat << EOF
Usage: $0 <folder_path>

Converts Mac files with resource forks to POMME-compatible AppleDouble format.

Arguments:
    folder_path    Path to folder containing Mac resource fork files

Examples:
    $0 "assets/Oberin Graphics"
    $0 "/path/to/mac/files"

What this script does:
1. Scans the folder for files with resource forks (..namedfork/rsrc)
2. Uses ditto+unzip method to convert each file to AppleDouble format
3. Creates .rsrc files with proper AppleDouble magic number (0x0005160700020000)
4. PRESERVES original files completely untouched
5. Works in temporary directories to avoid any conflicts

The resulting .rsrc files can be read by POMME's FSpOpenResFile() function.

Requirements:
- macOS (for ditto command)
- Files must have resource forks stored as extended attributes
- Write permissions in the target folder
EOF
}

# Function to check if a file has a resource fork
has_resource_fork() {
    local file="$1"
    [ -f "$file/..namedfork/rsrc" ] && [ -s "$file/..namedfork/rsrc" ]
}

# Function to check if file is already converted
already_converted() {
    local file="$1"
    [ -f "$file.rsrc" ]
}

# Function to verify AppleDouble format
verify_appledouble() {
    local file="$1"
    if [ ! -f "$file" ]; then
        return 1
    fi
    
    # Check for AppleDouble magic number: 0x0005160700020000
    local magic=$(hexdump -n 8 -e '8/1 "%02x"' "$file" 2>/dev/null)
    [ "$magic" = "0005160700020000" ]
}

# Function to convert a single file
convert_file() {
    local file="$1"
    local basename=$(basename "$file")
    local temp_dir="temp_conversion_$$"
    local temp_zip="${temp_dir}/${basename}.zip"
    local appledouble_file="${temp_dir}/._${basename}"
    local output_file="${file}.rsrc"
    
    print_info "Converting: $basename"
    
    # Step 1: Create temporary directory to avoid conflicts
    mkdir -p "$temp_dir"
    
    # Step 2: Create zip archive with ditto (preserves resource forks)
    if ! ditto -c -k "$file" "$temp_zip" 2>/dev/null; then
        print_error "Failed to create archive for $basename"
        rm -rf "$temp_dir"
        return 1
    fi
    
    # Step 3: Extract with unzip in temp directory (creates AppleDouble format)
    if ! (cd "$temp_dir" && unzip -o "$(basename "$temp_zip")" >/dev/null 2>&1); then
        print_error "Failed to extract archive for $basename"
        rm -rf "$temp_dir"
        return 1
    fi
    
    # Step 4: Find and copy AppleDouble file to .rsrc extension in original location
    # Handle potential filename encoding issues by looking for any ._* file
    local found_appledouble=""
    for candidate in "${temp_dir}"/._*; do
        if [ -f "$candidate" ]; then
            found_appledouble="$candidate"
            break
        fi
    done
    
    if [ -n "$found_appledouble" ] && [ -f "$found_appledouble" ]; then
        cp "$found_appledouble" "$output_file"
        
        # Step 5: Verify the conversion worked
        if verify_appledouble "$output_file"; then
            print_success "✓ $basename → ${basename}.rsrc (AppleDouble format, original preserved)"
        else
            print_warning "⚠ $basename converted but AppleDouble magic not detected"
        fi
    else
        print_error "AppleDouble file not created for $basename"
        rm -rf "$temp_dir"
        return 1
    fi
    
    # Step 6: Clean up temporary directory (original file untouched)
    rm -rf "$temp_dir"
    
    return 0
}

# Main function
main() {
    # Check arguments
    if [ $# -ne 1 ]; then
        print_error "Wrong number of arguments"
        show_usage
        exit 1
    fi
    
    local folder="$1"
    
    # Validate folder
    if [ ! -d "$folder" ]; then
        print_error "Folder does not exist: $folder"
        exit 1
    fi
    
    # Convert to absolute path
    folder=$(cd "$folder" && pwd)
    
    print_info "Converting resource fork files in: $folder"
    print_info "Using ditto+unzip method for AppleDouble format conversion"
    echo
    
    # Change to the target folder
    cd "$folder"
    
    local total_files=0
    local converted_files=0
    local skipped_files=0
    local failed_files=0
    
    # Process all files in the folder
    for file in *; do
        # Skip directories
        if [ -d "$file" ]; then
            continue
        fi
        
        # Skip files that are AppleDouble files themselves (but not the original files)
        if [[ "$file" == *.rsrc ]] && [[ "$file" == *.*.rsrc ]]; then
            continue
        fi
        
        total_files=$((total_files + 1))
        
        # Check if file has resource fork
        if ! has_resource_fork "$file"; then
            print_info "⊝ $file (no resource fork)"
            skipped_files=$((skipped_files + 1))
            continue
        fi
        
        # Check if already converted
        if already_converted "$file"; then
            print_info "⊝ $file (already has .rsrc file)"
            skipped_files=$((skipped_files + 1))
            continue
        fi
        
        # Convert the file
        if convert_file "$file"; then
            converted_files=$((converted_files + 1))
        else
            failed_files=$((failed_files + 1))
        fi
    done
    
    # Print summary
    echo
    print_info "Conversion Summary:"
    echo "  Total files processed: $total_files"
    echo "  Successfully converted: $converted_files"
    echo "  Skipped (no resource fork or already converted): $skipped_files"
    echo "  Failed conversions: $failed_files"
    
    if [ $failed_files -gt 0 ]; then
        echo
        print_warning "Some conversions failed. Check error messages above."
        exit 1
    elif [ $converted_files -gt 0 ]; then
        echo
        print_success "All resource fork files successfully converted to AppleDouble format!"
        print_info "POMME can now read these .rsrc files using FSpOpenResFile()"
    else
        echo
        print_info "No files needed conversion."
    fi
}

# Run main function with all arguments
main "$@"
