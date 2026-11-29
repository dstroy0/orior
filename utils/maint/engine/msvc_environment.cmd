@rem orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
@rem SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
@rem The environment that vcvars64.bat, the first word, sets for MSVC: the folders of its headers, of its libraries and
@rem of its assemblies, one line of name=value for each
@call %1 > nul
@echo INCLUDE=%INCLUDE%
@echo LIB=%LIB%
@echo LIBPATH=%LIBPATH%
