import mosaic

cmds = mosaic.list_commands()
for candidate in [
    "views.tool.python",
    "views.tool.python.toggle",
    "tool.python",
]:
    if candidate in cmds:
        mosaic.run_command(candidate)
        break
