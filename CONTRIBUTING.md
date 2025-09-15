# Contributing to Parallel Job Scheduler

Thank you for your interest in contributing to the Parallel Job Scheduler project! This document provides guidelines and information for contributors.

## Getting Started

### Prerequisites

- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.10 or higher
- Git

### Setting Up Development Environment

1. Fork the repository on GitHub
2. Clone your fork locally:
   ```bash
   git clone https://github.com/yourusername/parallel_job_scheduler.git
   cd parallel_job_scheduler
   ```

3. Create a build directory:
   ```bash
   mkdir build && cd build
   cmake ..
   make -j$(nproc)
   ```

4. Run tests to ensure everything works:
   ```bash
   ./example
   ```

## Development Guidelines

### Code Style

- Follow C++17 standards
- Use meaningful variable and function names
- Add comments for complex logic
- Keep functions focused and small
- Use RAII principles

### Testing

- Add unit tests for new functionality
- Ensure all tests pass before submitting
- Test on multiple platforms if possible

### Commit Messages

Use clear, descriptive commit messages:
```
feat: add new scheduling algorithm
fix: resolve deadlock in worker threads
docs: update README with new features
test: add unit tests for resource manager
```

## Submitting Changes

1. Create a feature branch:
   ```bash
   git checkout -b feature/your-feature-name
   ```

2. Make your changes and test them thoroughly

3. Commit your changes:
   ```bash
   git add .
   git commit -m "feat: add your feature description"
   ```

4. Push to your fork:
   ```bash
   git push origin feature/your-feature-name
   ```

5. Create a Pull Request on GitHub

## Areas for Contribution

- **Performance Optimization**: Improve scheduling algorithms or resource management
- **New Features**: Add new scheduling algorithms, monitoring tools, or interfaces
- **Documentation**: Improve README, add code comments, or create tutorials
- **Testing**: Add more comprehensive tests or improve test coverage
- **Platform Support**: Add support for additional operating systems
- **Bug Fixes**: Fix issues reported in the issue tracker

## Reporting Issues

When reporting issues, please include:

- Operating system and version
- Compiler version
- Steps to reproduce the issue
- Expected vs actual behavior
- Any relevant error messages or logs

## Code Review Process

- All contributions require review before merging
- Reviewers will check for code quality, functionality, and testing
- Address feedback promptly and professionally
- Be open to suggestions and improvements

## License

By contributing to this project, you agree that your contributions will be licensed under the MIT License.

## Questions?

Feel free to open an issue for questions or start a discussion. We're here to help!
