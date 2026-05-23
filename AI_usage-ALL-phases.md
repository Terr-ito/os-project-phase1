Google Gemini.

--- Phase 1 ---

Prompt: Outline and give me the first steps to start this project 
Response: Initialize version control, defines the data structure and gives skeleton functions for commands

Prompt: Do a city_manager.h with the functions I should have/make in the project 
Response: The current city_manager.h

Prompt: Gave a WIP code and asked if it is fine 
Response: Added various error checks including sizeof(Report) in main

Prompt: Gave the code to check for an error in remove_record regarding ID renaming/changing 
Response: Fixed the code

Prompt: Gave the code and asked for the helper and filter function 
Response: Succesfully made the helpers and they needed no changing

Prompt: Asked for text formatting and comments 
Response: A minor overhaul of the code where I cut cluttered comments

--- Phase 2 ---

Prompt: Give me an outline of what I need to achieve for each part of this phase
Response: Clear goals and useful functions for every part

Prompt: Asked if my remove_district is ok
Response: Added some checks including a check after execlp

Prompt: Asked why execlp doesn't trigger the exit(1) command right after it everytime
Response: Explained the concept of process replacement and how exec functions only return if they fail

Prompt: Configure SIGINT and SIGUSR1
Response: Provided the code in monitor_reports.c

--- Phase 3 ---

Prompt: Why is my read() not working
Response: It only moves raw bytes. It will not automatically put a null-terminator etc. + Changed strcmp() to strstr()

Prompt: Monitor start messages appear only when closing
Response: Stdout becomes fully buffered/block buffered. Printf calls sit inside an internal memory buffer. Added setbuf(stdout, NULL). Monitor will now instantly push every printf

Prompt: Asked for scorer.c tips
Respone: InspectorWorkload and tips on how I should read reports


