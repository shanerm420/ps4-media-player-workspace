# Resolve the workspace root from this file, not the caller's cwd.
_ENV_ROOT=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]:-$0}")" && pwd)
export PATH="$HOME/llvm18/bin:$_ENV_ROOT/bin:$_ENV_ROOT/gpu-proof/bin:$_ENV_ROOT/gpu-proof/toolchain/bin:$PATH"
export OO_PS4_TOOLCHAIN="$HOME/openorbis/PS4Toolchain"
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH="$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu:/tmp/tinfo5/lib/x86_64-linux-gnu"
