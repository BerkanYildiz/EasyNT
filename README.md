# EasyNT

**Streamlined Windows Kernel API wrapper that simplifies existing functions and provides extended functionality for enterprise drivers and filters.**

## Overview

EasyNT makes Windows Kernel development more accessible by providing a simplified interface to the Windows Native API (NTAPI). It wraps complex kernel functions with easier-to-use alternatives and includes additional utilities commonly needed in enterprise driver and filter development.

## Features

- **Simplified API**: Streamlined wrappers around complex Windows Kernel functions
- **Extended Functionality**: Additional utilities for enterprise driver development
- **Production Ready**: Designed for use in professional driver and filter projects
- **Well Documented**: Clear examples and comprehensive documentation

## Getting Started

### Prerequisites

- Windows Driver Kit (WDK)
- Visual Studio with C/C++ development tools
- Windows 10/11 SDK

### Installation

1. Clone the repository:
```bash
git clone https://github.com/BerkanYildiz/EasyNT.git
```

2. Include the library in your project
3. Link against the appropriate libraries

### Basic Usage

```c
#include <EasyNT.h>
```

## Documentation

Every function is documented with XML doc comments in the headers under `src/Headers`.

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

## License

This project is licensed under the [LICENSE](LICENSE) file in the repository.

## Support

If you encounter any issues or have questions, please open an issue on GitHub.
