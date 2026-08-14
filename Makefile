# Nocturne Root Makefile
# Convenience targets for the project

.PHONY: docs docs-check docs-index docs-clean help

# Documentation targets
docs:
	$(MAKE) -C docs all

docs-check:
	$(MAKE) -C docs check

docs-index:
	$(MAKE) -C docs index

docs-clean:
	$(MAKE) -C docs clean

# Help
help:
	@echo "Nocturne Build Targets"
	@echo ""
	@echo "Documentation:"
	@echo "  make docs          - Validate docs and generate index"
	@echo "  make docs-check    - Validate all doc files exist"
	@echo "  make docs-index    - Generate API reference index"
	@echo "  make docs-clean    - Clean generated doc files"
	@echo ""
	@echo "Build (via CMake):"
	@echo "  cmake -B build -DCMAKE_BUILD_TYPE=Release"
	@echo "  cmake --build build -j\$$(nproc)"
	@echo ""
	@echo "Tests:"
	@echo "  cmake -B build -DNOCTURNE_BUILD_TESTS=ON"
	@echo "  cmake --build build"
	@echo "  cd build && ctest --output-on-failure"
