#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <sys/errno.h>
#include <linux/ptrace.h>
#include <cstdlib>
#include <string>
#include <climits>
#include <vector>


// FIFO Function
// Logic referenced https://www.geeksforgeeks.org/dsa/program-page-replacement-algorithms-set-2-fifo/
bool fifo(std::vector<unsigned long long>& pages, unsigned long long page_num, int page_alloc){
	
	// Checks if page is in memory
	for (unsigned long long page : pages){
		if (page == page_num) {
			return false;
		}
	}
	
	// Adds page if space allows
	if (pages.size() < page_alloc){
		pages.push_back(page_num);
	}
	else {
		// Remove the first page while adding new page
		pages.erase(pages.begin());
		pages.push_back(page_num);
	}
	
	return true;
}

// LRU Function
// Logic Reference - https://www.geeksforgeeks.org/dsa/program-for-least-recently-used-lru-page-replacement-algorithm/
bool lru(std::vector<unsigned long long>& pages, std::vector<int>& indexes, unsigned long long page_num, int page_alloc, int mref){
	
	// Checks if the page is in memory
	for (int i = 0; i < pages.size(); i++){
		// If in memory, change the current index to most recent
		if (pages[i] == page_num){
			indexes[i] = mref;
			return false;
		}
	}
	
	// Adds page if space allows
	if (pages.size() < page_alloc){
                pages.push_back(page_num);
		indexes.push_back(mref);
        }
	else {
		// Finds oldest reference
		int lru = 0;
		for (int i = 1; i < indexes.size(); i++){
			if (indexes[i] < indexes[lru]){
				lru = i;
			}
		}

		// Remove the last used page
		pages.erase(pages.begin() + lru);
		indexes.erase(indexes.begin() + lru);
		
		// Add new page
		pages.push_back(page_num);
		indexes.push_back(mref);
	}
	
	return true;
}

// Clock Function
// Logic used from https://www.geeksforgeeks.org/operating-systems/second-chance-or-clock-page-replacement-policy/
bool clock(std::vector<unsigned long long>& clock_pages, std::vector<bool>& second_chance, unsigned long long page_num, int frames, int& pointer){
	// Checks if the page is in memory
	for (int i = 0; i < frames; i++){
		if (clock_pages[i] == page_num){
			second_chance[i] = true;
			
			return false;
		}
	}
		
	while (true){
		// Checks for page; repalces it
		if (!second_chance[pointer]){
			clock_pages[pointer] = page_num;
			second_chance[pointer] = true;
			
			// Move pointer in RR manner
			pointer = (pointer + 1) % frames;
			break;
	
		}
		// Remove second chance and move to the next
		second_chance[pointer] = false;
		pointer = (pointer + 1) % frames;

	}
	return true;
}

// LFU Function
// logic refernece - https://www.geeksforgeeks.org/operating-systems/page-faults-in-lfu-implementation
bool lfu(std::vector<unsigned long long>& pages, std::vector<int>& freq, unsigned long long page_num, int page_alloc){
	// Checks if the page is in memory
	for (int i = 0; i < pages.size(); i++){
		// Increase page ref freq
                if (pages[i] == page_num){
			freq[i]++;
                        return false;
                }
        }
	
	// Adds page
        if (pages.size() < page_alloc){
                pages.push_back(page_num);
		freq.push_back(1);
        }
        else {
		// Finds page with lowest ref frequency and removes
		int lfu = 0;
		for (int i = 1; i < freq.size(); i++){
			if (freq[i] < freq[lfu]){
				lfu = i;
			}
		}
		
		pages.erase(pages.begin() + lfu);
		freq.erase(freq.begin() + lfu);

		// Adds new page
		pages.push_back(page_num);
		freq.push_back(1);
	}
	return true;
}


int main(int argc, char* argv[]) {
	// Default settings and initializations
	std::string policy = "";
	int page_alloc = 10;
	bool verbosity = false;
	bool quiet = false;
	int opt;
	long page_size = sysconf(_SC_PAGESIZE);
	int mref = 0;
	int page_faults = 0;
	std::vector<unsigned long long> pages;
	std::vector<int> indexes; // LRU
	std::vector<int> freq;  // LFU
	int pointer = 0;	// Clock

	// Parsing commands for accepting flags
	// Using opt function - https://www.geeksforgeeks.org/c/getopt-function-in-c-to-parse-command-line-arguments/
	while ((opt = getopt(argc, argv, "+p:n:vq")) != -1){
	
		switch (opt){
		
		case 'p':
			policy = optarg;
			// Checks if policy is one of these given policy options
			if (policy != "fifo" && policy != "lru" && policy != "clock" &&
					policy != "lfu"){
				std::cerr << "Invalid replacement policy\n";
				return 1;
			}
			break;
		case 'n': {
			// Converts into integer
			char* end;
			long value = strtol(optarg, &end, 10);
		
			if (*optarg == '\0' || *end != '\0' ||
					value <= 0 || value > INT_MAX )
			{ std::cerr << "Invalid page allocation\n";
				return 1;
			}

			page_alloc = static_cast<int>(value);
			break;
		}

		case 'v':
			verbosity = true;
			break;
		
		case 'q':
			quiet = true;
			break;
			
		
		default:
			std::cerr << "Invalid argument/n";
			return 1;
		}
	}
	
	// Checks if there is a given policy	
	if (policy.empty()){
		std::cerr << "Please enter a replacement policy.\n";
		return 1;
	}
	
	// Checks if there was a given executable
	if (optind >= argc) {
		std::cerr << "No given executable has been specified.\n";
		return 1;
	}
	
	// Initializationf or clock pages 
	std::vector<unsigned long long> clock_pages(page_alloc, ULLONG_MAX); 
	std::vector<bool> second_chance(page_alloc, false);
	pid_t ch_pid = fork();

	if (ch_pid == 0) {
		// Tell parent to trace this process
		ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
		raise(SIGSTOP); // stop myself so the parent can start tracing
		execvp(argv[optind], &argv[optind]);
		exit(1);
	} else {

		// Wait for the child to stop before starting to trace its system calls
		wait(nullptr);


		// Start tracing at the (first) system call of the child process
		// PTRACE_SINGLESTEP use
		ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
		//perror("After PTRACE_SYSCALL");
		
		unsigned long long previous_page = 0;

		while(true) {
			// Wait for child process
			pid_t who = wait(nullptr);
			if (who == -1 || errno) break;
			
			// Get the child's CPU regs
			struct user_regs_struct regs;
			
			// PTRACE_GETREGS use
			ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, nullptr, &regs);


			// Print instruction address
			unsigned long long mem_addr = regs.rip;
			unsigned long long page_num = mem_addr / page_size;
			bool new_page = (page_num != previous_page);
			
			// Increment memory refernece count
			mref++;
		
			// Statements checking which policy was chosen; will run the given policy
			
			bool page_fault = false;
			
			if (policy == "fifo"){
				page_fault = fifo(pages, page_num, page_alloc);
			}
			else if (policy == "lru"){
                                page_fault = lru(pages, indexes, page_num, page_alloc, mref);
                        }
			else if (policy == "clock"){
                                page_fault = clock(clock_pages, second_chance, page_num, page_alloc, pointer);
                        }
			else if (policy == "lfu"){
                                page_fault = lfu(pages, freq, page_num, page_alloc);
                        }

			// Increment page fault counter 	
			if (page_fault){
				page_faults++;
			}
		
			// Display queries
			if (quiet){
				if (page_fault){
					std::printf("Page Fault #%d at %llx\n", page_faults, mem_addr);
				}
			}
			else if (verbosity){
				if (new_page){
					std::printf("[%d/%d] at %llx Page: %llu\n", mref, page_faults, mem_addr, page_num); 
				}
				else {
					std::printf("[%d/%d] at %llx\n", mref, page_faults, mem_addr);			
				}
			}
			else {
				if (new_page){
					std::printf("[%d/%d] at %llx Page: %llu\n", mref, page_faults, mem_addr, page_num);
				}
			}
			
			// If a new page is found, update the previous page
			if (new_page) {
				previous_page = page_num;
			}			
 
			// Continue tracing to the next system call of the child process
			ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
		}
		// Final output print statement
		if (quiet && mref > 0){
			std::printf("Page Allocation: %d, RefCount: %d, Page Faults: %d (%.4f%%)\n", 
			page_alloc, mref, page_faults, (double)page_faults / mref * 100);
               	}
	}
	return 0;
}
