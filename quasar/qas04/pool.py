"""Bounded host-side transient resource pool.

This utility demonstrates safe lifetime reuse for callers that explicitly
provide resource factories/disposal callbacks. It is not wired to RADV BO
allocation and must not be described as GPU-memory optimization until a
native caller integrates it.
"""
from __future__ import annotations

from collections import OrderedDict
from dataclasses import dataclass
from threading import RLock
from typing import Callable, Generic, TypeVar

T = TypeVar("T")


@dataclass
class _Entry(Generic[T]):
    resource: T
    size_bytes: int


class TransientResourcePool(Generic[T]):
    def __init__(self, max_bytes: int, disposer: Callable[[T], None] | None = None):
        if max_bytes < 0:
            raise ValueError("max_bytes must be non-negative")
        self.max_bytes = int(max_bytes)
        self.disposer = disposer or (lambda resource: None)
        self._entries: OrderedDict[str, _Entry[T]] = OrderedDict()
        self._bytes = 0
        self._lock = RLock()
        self._hits = self._misses = self._evictions = 0

    def acquire(self, key: str) -> T | None:
        with self._lock:
            entry = self._entries.pop(key, None)
            if entry is None:
                self._misses += 1
                return None
            self._entries[key] = entry
            self._hits += 1
            return entry.resource

    def release(self, key: str, resource: T, size_bytes: int) -> bool:
        size = int(size_bytes)
        if not key or size < 0:
            raise ValueError("key must be non-empty and size_bytes non-negative")
        if size > self.max_bytes or self.max_bytes == 0:
            self.disposer(resource)
            return False
        with self._lock:
            previous = self._entries.pop(key, None)
            if previous is not None:
                self._bytes -= previous.size_bytes
                self.disposer(previous.resource)
            while self._entries and self._bytes + size > self.max_bytes:
                _, victim = self._entries.popitem(last=False)
                self._bytes -= victim.size_bytes
                self._evictions += 1
                self.disposer(victim.resource)
            self._entries[key] = _Entry(resource, size)
            self._bytes += size
            return True

    def clear(self) -> None:
        with self._lock:
            entries = list(self._entries.values())
            self._entries.clear()
            self._bytes = 0
        for entry in entries:
            self.disposer(entry.resource)

    def stats(self) -> dict:
        with self._lock:
            return {
                "entries": len(self._entries),
                "retained_bytes": self._bytes,
                "budget_bytes": self.max_bytes,
                "hits": self._hits,
                "misses": self._misses,
                "evictions": self._evictions,
            }
