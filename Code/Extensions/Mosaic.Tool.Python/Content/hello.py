import mosaic

print("Hello from Python content script")

# List some commands and run one if available
cmds = mosaic.list_commands()
print("Available commands:", len(cmds))

# Try running an extensions info or sample command if present
for candidate in [
    "python.sample",
    "extension.load",
]:
    if candidate in cmds:
        print("Running:", candidate)
        mosaic.run_command(candidate)
        break
