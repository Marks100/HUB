#!/usr/bin/env ruby
# frozen_string_literal: true

#==================================================================================================
# Script: list_git_changes.rb
# Description: Lists and manages C/H files that have changes in git
# Usage: ruby list_git_changes.rb [options]
#==================================================================================================

require 'docopt'

#==================================================================================================
# Constants
#==================================================================================================

DOCSTRING = <<~DOCOPT
  Git Changes Report - C/H Files Manager

  Lists and manages C/H files that are tracked in git and have changes.

  Usage:
    list_git_changes.rb [options]
    list_git_changes.rb -h | --help
    list_git_changes.rb --version

  Options:
    -r, --revert       Revert all changes to tracked C files
    -v, --verbose      Show detailed git status
    --no-color         Disable colored output
    -h, --help         Show this help message
    --version          Show version

  Examples:
    ruby list_git_changes.rb              # Shows tracked C files with changes
    ruby list_git_changes.rb --revert     # Revert all C file changes
    ruby list_git_changes.rb --verbose    # Show with detailed git status

DOCOPT

VERSION = '1.0.0'

# Color codes for terminal output
class Colors
  RESET   = "\e[0m"
  RED     = "\e[31m"
  GREEN   = "\e[32m"
  YELLOW  = "\e[33m"
  BLUE    = "\e[34m"
  MAGENTA = "\e[35m"
  CYAN    = "\e[36m"
end

#==================================================================================================
# Helper Methods
#==================================================================================================

# Colorize text output
def colorize(text, color, use_color)
  use_color ? "#{color}#{text}#{Colors::RESET}" : text
end

# Check if file is a C source or header file
def c_file?(filename)
  filename.end_with?('.c', '.h')
end

# Check how many lines changed in a file
def get_changed_lines_count(file)
  diff_output = `git diff HEAD -- "#{file}"`
  # Count lines that start with + or - (excluding +++ and ---)
  changed_lines = diff_output.lines.select { |line| line.match?(/^[+-]/) && !line.match?(/^[+-]{3}/) }
  changed_lines.count
end

# Get C/H files with only single-line changes (1 deletion + 1 addition = 2 lines)
def get_single_line_change_files
  all_files = `git diff HEAD --name-only`.split("\n").select { |f| c_file?(f) }
  all_files.select { |f| get_changed_lines_count(f) == 2 }
end

#==================================================================================================
# Action Methods
#==================================================================================================

# Revert all modified C files
def revert_c_files(options)
  single_line_files = get_single_line_change_files
  
  if single_line_files.empty?
    puts colorize("No files to revert.", Colors::YELLOW, !options['--no-color'])
  else
    # Show and revert files
    single_line_files.each { |f| puts f }
    puts colorize("\n[!] Reverting #{single_line_files.count} file(s).", Colors::YELLOW, !options['--no-color'])
    files_list = single_line_files.join(' ')
    system("git restore #{files_list} 2> NUL")
  end
end

# Display detailed git status
def display_verbose_status(options)
  if options['--verbose']
    puts colorize("\n=== Detailed Git Status ===\n", Colors::MAGENTA, !options['--no-color'])
    system('git status')
  end
end

#==================================================================================================
# Main Program
#==================================================================================================

# Parse command line arguments
begin
  options = Docopt::docopt(DOCSTRING, version: VERSION)
rescue Docopt::Exit => e
  puts e.message
  exit
end

# Handle revert action (exits after completion)
if options['--revert']
  revert_c_files(options)
  exit 0
end

# Get only files with single-line changes
single_line_files = get_single_line_change_files

# Display files
single_line_files.each { |f| puts f }

# Display summary
puts "=== Total C,H Files with ONLY Date/Time/Timestamp Changes: #{single_line_files.count} ==="

# Display verbose status if requested
display_verbose_status(options)
