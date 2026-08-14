# Nocturne Documentation Build
# Usage: make docs [target]
# Targets: all (default), check, index, clean

.PHONY: all check index clean help

# Documentation output directory
DOCS_DIR := .
API_DIR := $(DOCS_DIR)/api
GUIDE_DIR := $(DOCS_DIR)/guides
EXAMPLE_DIR := $(DOCS_DIR)/examples

# API docs (one per public header)
API_DOCS := \
	$(API_DIR)/archive.h.md \
	$(API_DIR)/authenticode.h.md \
	$(API_DIR)/bloom_filter.h.md \
	$(API_DIR)/dir_crawler.h.md \
	$(API_DIR)/hash_engine.h.md \
	$(API_DIR)/logger.h.md \
	$(API_DIR)/ndb.h.md \
	$(API_DIR)/pe_parser.h.md \
	$(API_DIR)/rcu_swap.h.md \
	$(API_DIR)/scan_result.h.md \
	$(API_DIR)/simd_matcher.h.md \
	$(API_DIR)/stream_reader.h.md \
	$(API_DIR)/tui_monitor.h.md \
	$(API_DIR)/version.h.md \
	$(API_DIR)/yara_engine.h.md

# Guide docs
GUIDE_DOCS := \
	$(GUIDE_DIR)/user-guide.md \
	$(GUIDE_DIR)/developer-guide.md

# Example files
EXAMPLE_FILES := \
	$(EXAMPLE_DIR)/stream_reader_example.cpp \
	$(EXAMPLE_DIR)/hash_engine_example.cpp \
	$(EXAMPLE_DIR)/simd_matcher_example.cpp \
	$(EXAMPLE_DIR)/bloom_filter_example.cpp \
	$(EXAMPLE_DIR)/yara_engine_example.cpp \
	$(EXAMPLE_DIR)/archive_example.cpp \
	$(EXAMPLE_DIR)/logger_example.cpp \
	$(EXAMPLE_DIR)/scan_result_example.cpp \
	$(EXAMPLE_DIR)/rcu_swap_example.cpp

# All documentation files
ALL_DOCS := $(API_DOCS) $(GUIDE_DOCS) $(EXAMPLE_FILES) \
	$(DOCS_DIR)/architecture.md \
	$(DOCS_DIR)/CHANGELOG.md

# Default target: validate all docs exist and are non-empty
all: check index
	@echo ""
	@echo "=== Nocturne Documentation ==="
	@echo "API docs:      $(words $(API_DOCS)) files"
	@echo "Guides:        $(words $(GUIDE_DOCS)) files"
	@echo "Examples:      $(words $(EXAMPLE_FILES)) files"
	@echo "Total:         $(words $(ALL_DOCS)) files"
	@echo ""
	@echo "Documentation is up to date."

# Check that all documentation files exist and are non-empty
check:
	@echo "Checking documentation files..."
	@for f in $(ALL_DOCS); do \
		if [ ! -f "$$f" ]; then \
			echo "MISSING: $$f"; \
			exit 1; \
		fi; \
		if [ ! -s "$$f" ]; then \
			echo "EMPTY: $$f"; \
			exit 1; \
		fi; \
		echo "  OK: $$f"; \
	done
	@echo "All documentation files present and non-empty."

# Generate the API index
index: check
	@echo "Generating API index..."
	@echo "# Nocturne API Reference" > $(API_DIR)/INDEX.md
	@echo "" >> $(API_DIR)/INDEX.md
	@echo "Auto-generated index of all public API documentation." >> $(API_DIR)/INDEX.md
	@echo "" >> $(API_DIR)/INDEX.md
	@echo "## Headers" >> $(API_DIR)/INDEX.md
	@echo "" >> $(API_DIR)/INDEX.md
	@for f in $(API_DOCS); do \
		name=$$(basename "$$f" .md); \
		echo "- [$name]($$f)" >> $(API_DIR)/INDEX.md; \
	done
	@echo "" >> $(API_DIR)/INDEX.md
	@echo "## Guides" >> $(API_DIR)/INDEX.md
	@echo "" >> $(API_DIR)/INDEX.md
	@for f in $(GUIDE_DOCS); do \
		name=$$(basename "$$f" .md); \
		echo "- [$name]($$f)" >> $(API_DIR)/INDEX.md; \
	done
	@echo "" >> $(API_DIR)/INDEX.md
	@echo "## Examples" >> $(API_DIR)/INDEX.md
	@echo "" >> $(API_DIR)/INDEX.md
	@for f in $(EXAMPLE_FILES); do \
		name=$$(basename "$$f" .cpp); \
		echo "- [$name]($$f)" >> $(API_DIR)/INDEX.md; \
	done
	@echo "API index generated: $(API_DIR)/INDEX.md"

# Clean generated files
clean:
	rm -f $(API_DIR)/INDEX.md
	@echo "Cleaned generated files."

# Show help
help:
	@echo "Nocturne Documentation Build"
	@echo ""
	@echo "Targets:"
	@echo "  all     - Check docs and generate index (default)"
	@echo "  check   - Validate all doc files exist and are non-empty"
	@echo "  index   - Generate API reference index"
	@echo "  clean   - Remove generated files"
	@echo "  help    - Show this help"
	@echo ""
	@echo "Usage: make docs"
	@echo "       make docs check"
	@echo "       make docs index"
