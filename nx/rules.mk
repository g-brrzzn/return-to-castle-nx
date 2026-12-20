#############################################################################
# Return to Castle NX - Nintendo Switch build rules
#
# Included at the end of SP/Makefile, once the upstream object lists
# (Q3GOBJ, Q3CGOBJ, Q3UIOBJ) exist.
#
# The Switch has no dlopen, so qagame, cgame and ui are linked into the
# executable. Each module is first pre-linked into one relocatable object,
# then every symbol except its two entry points is made local and those two
# are renamed (qagame_vmMain, cgame_dllEntry, ...). That keeps the many
# functions the modules and the engine share (Q_strncpyz, bg_*, ...) from
# clashing at link time, without touching the module sources.
#############################################################################

ifeq ($(PLATFORM),switch)

NX_MODULE_OBJS = $(B)/nx/qagame.o $(B)/nx/cgame.o $(B)/nx/ui.o

# nx/module.ld.in also gathers each module's data and bss into one section
# each with start/end symbols, so nx_modules.c can reset them on a reload.
NX_MODULE_SYMS = vmMain dllEntry data_start data_end bss_start bss_end

define NX_PRELINK_MODULE
$(echo_cmd) "NX_MODULE $@"
@$(MKDIR) $(dir $@)
$(Q)sed 's/MODULE/$(1)/g' $(NX_DIR)/module.ld.in > $@.ld
$(Q)$(NX_LD) -r -T $@.ld -o $@.tmp $(filter %.o,$^)
$(Q)$(NX_OBJCOPY) --redefine-sym vmMain=$(1)_vmMain \
	--redefine-sym dllEntry=$(1)_dllEntry $@.tmp $@.renamed
$(Q)$(NX_OBJCOPY) $(foreach s,vmMain dllEntry,--keep-global-symbol=$(1)_$(s)) \
	$(foreach s,data_start data_end bss_start bss_end,--keep-global-symbol=nx_$(1)_$(s)) \
	$@.renamed $@
@rm -f $@.tmp $@.renamed $@.ld
endef

$(B)/nx/qagame.o: $(Q3GOBJ) $(NX_DIR)/module.ld.in
	$(call NX_PRELINK_MODULE,qagame)

$(B)/nx/cgame.o: $(Q3CGOBJ) $(NX_DIR)/module.ld.in
	$(call NX_PRELINK_MODULE,cgame)

$(B)/nx/ui.o: $(Q3UIOBJ) $(NX_DIR)/module.ld.in
	$(call NX_PRELINK_MODULE,ui)

# Switch-only engine code (static module table, libnx start-up). The link
# recipe expands $(Q3OBJ) when it runs, so appending here is enough for the
# command line; the extra prerequisite line makes sure they get built.
NX_ENGINE_OBJS = $(B)/client/nx_main.o $(B)/client/nx_modules.o \
	$(B)/client/nx_posix.o $(B)/client/nx_env.o $(B)/client/nx_log.o \
	$(B)/client/nx_console.o $(B)/client/nx_frame.o $(B)/client/nx_crash.o \
	$(B)/client/nx_error.o $(B)/client/nx_applet.o $(B)/client/nx_input.o \
	$(B)/client/nx_uipad.o $(B)/client/nx_readback.o \
	$(B)/client/nx_textinput.o $(B)/client/nx_gyro.o $(B)/client/nx_aimassist.o $(B)/client/nx_look.o $(B)/client/nx_rumble.o $(B)/client/nx_stats.o \
	$(B)/client/nx_sys.o $(B)/client/nx_watchdog.o \
	$(B)/client/nx_profiler.o $(B)/client/nx_flares.o \
	$(B)/client/nx_cores.o $(B)/client/nx_dlight.o $(B)/client/nx_draw.o $(B)/client/nx_spline.o $(B)/client/nx_gputime.o \
	$(B)/client/nx_fscensus.o $(B)/client/nx_texstage.o $(B)/client/nx_crc.o \
	$(B)/client/nx_pgo.o
Q3OBJ += $(NX_ENGINE_OBJS)

$(B)/$(CLIENTBIN)$(FULLBINEXT): $(NX_MODULE_OBJS) $(NX_ENGINE_OBJS)

$(B)/client/nx_%.o: $(NX_DIR)/code/nx_%.c
	$(DO_CC)

# Header dependencies of the nx objects (the upstream list only covers its own).
ifneq ($(B),)
-include $(NX_ENGINE_OBJS:%.o=%.d)
endif

# Builds only the three pre-linked game modules. They need no SDL, so this
# target works before the client's dependencies are installed.
nx-modules:
	@$(MAKE) nx-modules-in-build-dir B=$(BR) \
	  CFLAGS="$(CFLAGS) $(BASE_CFLAGS) $(DEPEND_CFLAGS)" \
	  OPTIMIZE="-DNDEBUG $(OPTIMIZE)" OPTIMIZEVM="-DNDEBUG $(OPTIMIZEVM)" V=$(V)

nx-modules-in-build-dir: makedirs
	@$(MAKE) $(NX_MODULE_OBJS) B=$(B) CFLAGS="$(CFLAGS)" \
	  OPTIMIZE="$(OPTIMIZE)" OPTIMIZEVM="$(OPTIMIZEVM)" V=$(V)

.PHONY: nx-modules nx-modules-in-build-dir

endif
