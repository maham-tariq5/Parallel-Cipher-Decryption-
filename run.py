import os
import subprocess
import csv
import statistics

batch_file = "experiment.txt"
word_list = "words.txt"

# Capped at p = 4 like my docker configs for cores
configs = [
    ("Serial", "./decryptSerial", None),
    ("Parallel (p=2)", "./decryptParallel", 2),
    ("Parallel (p=3)", "./decryptParallel", 3),
    ("Parallel (p=4)", "./decryptParallel", 4)
]

# Create a folder to store the stderr outputs 
os.makedirs("raw_stderr_logs", exist_ok=True)
results_data = []

for name, executable, p in configs:
    print(f"\n==========================================")
    print(f"Starting {name} (10 runs)...")
    print(f"==========================================")
    
    for i in range(1, 11):
        
        print(f"  [Running] {name} - Run {i}/10...", end="", flush=True)
        
        if p is None:
            cmd = [executable, batch_file, word_list]
        else:
            cmd = ["mpiexec", "-n", str(p), executable, batch_file, word_list]
        
        # Execute the C program and capture stdout and stderr
        result = subprocess.run(cmd, capture_output=True, text=True)
        
        # Keep the full stderr output 
        if p is not None:
            stderr_filename = f"raw_stderr_logs/p{p}_run{i}_stderr.txt"
            with open(stderr_filename, "w") as err_file:
                err_file.write(result.stderr)
        
        # Parsing time
        output = result.stdout + result.stderr
        time_val = None
        for line in output.splitlines():
            if line.startswith("TIME:"):
                try:
                    time_val = float(line.split(":")[1].strip())
                except ValueError:
                    pass
                break
        
        if time_val is not None:
            results_data.append([name, i, time_val])
            print(f" Done ({time_val:.3f}s)") # Appends the time to the live output line
        else:
            print(f" error, Could not find TIME metric in output.")

# 1. Export all individual run data 
csv_filename = "experiment_all_runs.csv"
with open(csv_filename, "w", newline="") as csvfile:
    writer = csv.writer(csvfile)
    writer.writerow(["Configuration", "Run", "Time_Seconds"])
    writer.writerows(results_data)

# calc and print the Mean and Median TIME table 
print(" SUMMARY TABLE (Report Mean & Median TIME)")

print(f"{'Configuration':<18} | {'Mean (s)':<10} | {'Median (s)':<10}")
print("-" * 46)

for name, _, _ in configs:
    # Filter the times for the current configuration
    times = [row[2] for row in results_data if row[0] == name]
    if times:
        mean_time = statistics.mean(times)
        median_time = statistics.median(times)
        print(f"{name:<18} | {mean_time:<10.3f} | {median_time:<10.3f}")

print(f"-> Saved raw individual run data to: {csv_filename}")
print("-> Saved full stderr logs for Parallel runs in: raw_stderr_logs/")