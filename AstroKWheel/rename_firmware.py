Import("env")

# Mismo esquema de nombre que el enfocador y el rotador: equipo y version.
version = env.GetProjectOption("custom_version", "0.0.0")
env.Replace(PROGNAME=f"AstroKWheel-v{version}")
