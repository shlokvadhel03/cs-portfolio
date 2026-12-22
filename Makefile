PROJECTS = helpdesk netcheck buscheck clipfinder

all:
	for p in $(PROJECTS); do $(MAKE) -C projects/$$p $$p || exit 1; done

test:
	for p in $(PROJECTS); do $(MAKE) -C projects/$$p test || exit 1; done

clean:
	for p in $(PROJECTS); do $(MAKE) -C projects/$$p clean; done

.PHONY: all test clean
