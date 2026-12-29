# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The Windows calls that the harness makes for a child process and its job, through ctypes alone. Every call here
answers on Windows only."""

import ctypes
from ctypes import wintypes

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
TH32CS_SNAPTHREAD = 0x00000004
THREAD_SUSPEND_RESUME = 0x0002
CREATE_SUSPENDED = 0x00000004
INVALID_HANDLE = wintypes.HANDLE(-1).value
JOB_BASIC_ACCOUNTING = 1


class ThreadEntry(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("cntUsage", wintypes.DWORD),
        ("th32ThreadID", wintypes.DWORD),
        ("th32OwnerProcessID", wintypes.DWORD),
        ("tpBasePri", wintypes.LONG),
        ("tpDeltaPri", wintypes.LONG),
        ("dwFlags", wintypes.DWORD),
    ]


class JobAccounting(ctypes.Structure):
    _fields_ = [
        ("TotalUserTime", ctypes.c_longlong),
        ("TotalKernelTime", ctypes.c_longlong),
        ("ThisPeriodTotalUserTime", ctypes.c_longlong),
        ("ThisPeriodTotalKernelTime", ctypes.c_longlong),
        ("TotalPageFaultCount", wintypes.DWORD),
        ("TotalProcesses", wintypes.DWORD),
        ("ActiveProcesses", wintypes.DWORD),
        ("TotalTerminatedProcesses", wintypes.DWORD),
    ]


kernel32.OpenThread.restype = wintypes.HANDLE
kernel32.OpenThread.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel32.ResumeThread.restype = wintypes.DWORD
kernel32.ResumeThread.argtypes = [wintypes.HANDLE]
kernel32.CreateJobObjectW.restype = wintypes.HANDLE
kernel32.CreateJobObjectW.argtypes = [wintypes.LPVOID, wintypes.LPCWSTR]
kernel32.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
kernel32.QueryInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, wintypes.LPVOID, wintypes.DWORD,
                                               ctypes.POINTER(wintypes.DWORD)]
kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE


def threads_resumed(process_id):
    """Every thread of a process started with CREATE_SUSPENDED let run: how many were."""
    snapshot = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    if snapshot == INVALID_HANDLE:
        return 0
    entry = ThreadEntry()
    entry.dwSize = ctypes.sizeof(ThreadEntry)
    resumed = 0
    more = kernel32.Thread32First(snapshot, ctypes.byref(entry))
    while more:
        if entry.th32OwnerProcessID == process_id:
            thread = kernel32.OpenThread(THREAD_SUSPEND_RESUME, False, entry.th32ThreadID)
            if thread:
                resumed += 1 if kernel32.ResumeThread(thread) != 0xFFFFFFFF else 0
                kernel32.CloseHandle(thread)
        more = kernel32.Thread32Next(snapshot, ctypes.byref(entry))
    kernel32.CloseHandle(snapshot)
    return resumed


def job_joined(process_handle):
    """A job of the harness's own with the process in it. Every process that the process starts is then in it too.
    The call gives the job's handle, or None where the system refused one. The caller starts the process with
    CREATE_SUSPENDED and lets it run after it joins (threads_resumed). A process that already runs can start a child
    before it joins, and that child stays out."""
    job = kernel32.CreateJobObjectW(None, None)
    if not job:
        return None
    if not kernel32.AssignProcessToJobObject(job, process_handle):
        kernel32.CloseHandle(job)
        return None
    return job


def job_ended(job):
    """Every process in the job ended, whatever started it."""
    return bool(kernel32.TerminateJobObject(job, 124))


def job_processor_seconds(job):
    """The processor time that every process of the job used, the ended ones with those that run, in seconds. None
    where the system does not answer for the job."""
    accounting = JobAccounting()
    if not kernel32.QueryInformationJobObject(job, JOB_BASIC_ACCOUNTING, ctypes.byref(accounting),
                                              ctypes.sizeof(JobAccounting), None):
        return None
    return (accounting.TotalUserTime + accounting.TotalKernelTime) / 10_000_000


def job_processes_started(job):
    """How many processes started in the job, the ended ones with those that run. None where the system does not answer
    for the job."""
    accounting = JobAccounting()
    if not kernel32.QueryInformationJobObject(job, JOB_BASIC_ACCOUNTING, ctypes.byref(accounting),
                                              ctypes.sizeof(JobAccounting), None):
        return None
    return accounting.TotalProcesses


def idle_processor_seconds():
    """The time that the processors of the machine had no work, summed over each of them, in seconds. None where the
    system does not answer."""
    idle = wintypes.FILETIME()
    if not kernel32.GetSystemTimes(ctypes.byref(idle), None, None):
        return None
    return ((idle.dwHighDateTime << 32) | idle.dwLowDateTime) / 10_000_000
