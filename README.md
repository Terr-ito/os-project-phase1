# City Manager
### C program in the UNIX environment implementing a city infrastructure issue reporting and monitoring system.<br>

<p>City inspectors file structured reports about problems found across urban districts (damaged roads, broken lighting, flooding, etc.).
The system stores and organises these reports on disk, enforces access rules based on Unix file permissions and user roles, monitors districts through a background process coordinated via signals, and routes data between components using pipes and I/O redirection.</p>

### User Roles
<p>The application recognizes two distinct roles which are passed explicitly via the command line on every invocation:<br><br>  
  - <strong>Manager</strong>: Acts as the owner of the files and has full administrative access.<br>  
  - <strong>Inspector</strong>: Belongs to the file's group and has restricted access depending on the specific file.</p> 
  
### File and Directory Layout
<p>Each district is assigned a separate directory containing the following files:<br><br>
  - <strong>reports.dat</strong>: A binary file storing fixed-size records of issue reports.<br>  
  - <strong>district.cfg</strong>: A plain-text configuration file storing severity thresholds for escalation alerts.<br>  
  - <strong>logged_district</strong>: A plain-text log recording every action performed in the district.<br> 
  - <strong>Symbolic links</strong>: named 'active_reports-(district_id)' are created in the root directory to point directly to each district's binary report file.</p>

### Standalone Program: <code>monitor_reports</code>
<p>It creates or overwrites a hidden file named <code>.monitor_pid</code> to store its main process ID. 
The program only ends when it receives a SIGINT signal, at which point it prints a message to standard output and deletes the <code>.monitor_pid</code> file. It listens for SIGUSR1 signals, which serve as notifications 
that a new report has been added, and respond by writing a message to standard output.
The <code>city_manager</code> must log an acknowledgment of this notification in the corresponding district's log file.</p>

### Additional Program: <code>city_hub</code>
<p>It presents an interactive command-line interface. 
The program supports a <code>start_monitor</code> command, which creates a background child process that forks a modified version of the monitor. 
Reading the monitor's stdout, it actively displays its messages to the user and prints a specific notification if the monitor ends. 
Additionally, it features a <code>calculate_scores</code> command that spawns separate <code>scorer</code> processes for each provided district to compute inspector workloads. 
The hub sets up pipes and redirects each scorer's standard output, collecting their plain-text summaries to print a combined workload report.</p>

### Available Commands for <code>city_manager</code>
<table>
  <thead>
    <tr>
      <th>Command</th>
      <th>Role Required</th>
      <th>Description</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>add</code></td>
      <td>Both</td>
      <td>Append a new report to a district.</td>
    </tr>
    <tr>
      <td><code>list</code></td>
      <td>Both</td>
      <td>List all reports in a district, including file information and permission bits.</td>
    </tr>
    <tr>
      <td><code>view</code></td>
      <td>Both</td>
      <td>Print the full details of a specific report.</td>
    </tr>
    <tr>
      <td><code>remove_report</code></td>
      <td>Manager</td>
      <td>Remove a single report by shifting subsequent records using <code>lseek()</code> and truncating the file with <code>ftruncate()</code>.</td>
    </tr>
    <tr>
      <td><code>update_threshold</code></td>
      <td>Manager</td>
      <td>Update the severity threshold in the <code>district.cfg</code> configuration file.</td>
    </tr>
    <tr>
      <td><code>filter</code></td>
      <td>Both</td>
      <td>Filter and display reports matching specific condition strings.</td>
    </tr>
    <tr>
      <td><code>remove_district</code></td>
      <td>Manager</td>
      <td>Deletes the entire district directory, its contents, and the corresponding active symlink.</td>
    </tr>
  </tbody>
</table>

### Available Commands for <code>city_hub</code>
<table>
  <thead>
    <tr>
      <th>Command</th>
      <th>Role Required</th>
      <th>Description</th>
    </tr>
  </thead>
   <tbody>
    <tr>
      <td><code>start_monitor</code></td>
      <td>Both</td>
      <td>Forks a modified monitor redirecting its stdout through pipes</td>
    </tr>
    <tr>
      <td><code>calculate_scores</code></td>
      <td>Both</td>
      <td>It calculates a workload score for each inspector in that district, which is computed by summing the severity levels across all reports filed by that specific inspector.</td>
    </tr>
