import {
  AfterViewInit,
  ChangeDetectorRef,
  Component,
  ElementRef,
  EventEmitter,
  Input,
  OnChanges,
  Output,
  QueryList,
  SimpleChanges,
  ViewChild,
  ViewChildren
} from '@angular/core';
import { CommonModule } from '@angular/common';

export interface ChannelGridItem {
  index: number;
  channelNumber: number;
  name: string;
  title: string;
  isCurrent: boolean;
}

export function cleanChannelTitle(name: string): string {
  const trimmed = (name || '').trim();
  if (!trimmed) {
    return '';
  }
  const withoutExtension = trimmed
    .replace(/\.(mp4|mkv|webm|avi|mov|m4v|wmv|flv|ogv|3gp)$/i, '')
    .trim();
  return withoutExtension.length > 0 ? withoutExtension : trimmed;
}

export function formatChannelNumber(channelNumber: number): string {
  return String(Math.max(1, channelNumber)).padStart(2, '0');
}

@Component({
  selector: 'app-channel-grid',
  imports: [CommonModule],
  templateUrl: './channel-grid.html',
  styleUrl: './channel-grid.css'
})
export class ChannelGridComponent implements AfterViewInit, OnChanges {
  @Input() channels: ChannelGridItem[] = [];
  @Output() channelSelected = new EventEmitter<number>();
  @Output() closed = new EventEmitter<void>();

  @ViewChild('panel', { static: true }) panel!: ElementRef<HTMLElement>;
  @ViewChild('closeButton', { static: true }) closeButton!: ElementRef<HTMLButtonElement>;
  @ViewChildren('channelOption') channelOptions!: QueryList<ElementRef<HTMLButtonElement>>;

  private hasFocusedInitial = false;

  readonly formatNumber = formatChannelNumber;

  constructor(private cdr: ChangeDetectorRef) {}

  ngAfterViewInit(): void {
    setTimeout(() => {
      if (this.hasFocusedInitial) {
        return;
      }
      this.hasFocusedInitial = true;
      const initial = this.channels.findIndex(item => item.isCurrent);
      this.focusOption(initial >= 0 ? initial : 0);
    }, 0);
  }

  ngOnChanges(changes: SimpleChanges): void {
    if (changes['channels'] && this.hasFocusedInitial) {
      this.channelOptions?.forEach((option, index) => {
        option.nativeElement.setAttribute('tabindex', index === 0 ? '0' : '-1');
      });
    }
  }

  onBackdropClick(event: MouseEvent): void {
    event.preventDefault();
    event.stopPropagation();
    this.closed.emit();
  }

  onCloseClick(event: MouseEvent): void {
    event.preventDefault();
    event.stopPropagation();
    this.closed.emit();
  }

  onSelect(event: MouseEvent, index: number): void {
    event.preventDefault();
    event.stopPropagation();
    this.channelSelected.emit(index);
  }

  onPanelClick(event: MouseEvent): void {
    event.stopPropagation();
  }

  onKeyDown(event: KeyboardEvent): void {
    const key = event.key;
    const options = this.channelOptions ? this.channelOptions.toArray() : [];

    if (key === 'Escape') {
      event.preventDefault();
      event.stopPropagation();
      this.closed.emit();
      return;
    }

    if (key === 'Tab') {
      event.preventDefault();
      event.stopPropagation();
      this.moveFocusWithTab(event.shiftKey ? -1 : 1);
      return;
    }

    if (key === 'ArrowDown' || key === 'ArrowRight') {
      event.preventDefault();
      event.stopPropagation();
      this.moveOptionFocus(options, 1);
      return;
    }

    if (key === 'ArrowUp' || key === 'ArrowLeft') {
      event.preventDefault();
      event.stopPropagation();
      this.moveOptionFocus(options, -1);
      return;
    }

    if (key === 'Home') {
      event.preventDefault();
      event.stopPropagation();
      this.focusOption(0);
      return;
    }

    if (key === 'End') {
      event.preventDefault();
      event.stopPropagation();
      this.focusOption(options.length - 1);
      return;
    }

  }

  private optionsIndexOf(
    options: ElementRef<HTMLButtonElement>[],
    element: HTMLElement | null
  ): number | null {
    if (!element) {
      return null;
    }
    const index = options.findIndex(option => option.nativeElement === element);
    return index >= 0 ? index : null;
  }

  private moveOptionFocus(options: ElementRef<HTMLButtonElement>[], delta: number): void {
    if (options.length === 0) {
      return;
    }
    const activeIndex = this.optionsIndexOf(options, document.activeElement as HTMLElement | null);
    if (activeIndex === null) {
      this.focusOption(0);
      return;
    }
    const next = (activeIndex + delta + options.length) % options.length;
    this.focusOption(next);
  }

  private focusOption(index: number): void {
    const options = this.channelOptions ? this.channelOptions.toArray() : [];
    if (options.length === 0) {
      return;
    }
    const clamped = Math.max(0, Math.min(index, options.length - 1));
    const target = options[clamped].nativeElement;
    options.forEach((option, i) => {
      option.nativeElement.setAttribute('tabindex', i === clamped ? '0' : '-1');
    });
    target.focus();
    if (typeof target.scrollIntoView === 'function') {
      target.scrollIntoView({ block: 'nearest' });
    }
    this.cdr.markForCheck();
  }

  private moveFocusWithTab(direction: number): void {
    const options = this.channelOptions ? this.channelOptions.toArray() : [];
    const focusables: HTMLElement[] = [];
    if (this.closeButton?.nativeElement) {
      focusables.push(this.closeButton.nativeElement);
    }
    options.forEach(option => focusables.push(option.nativeElement));

    if (focusables.length === 0) {
      return;
    }
    const activeIndex = focusables.indexOf(document.activeElement as HTMLElement);
    const next = (Math.max(activeIndex, 0) + direction + focusables.length) % focusables.length;
    focusables[next].focus();
  }
}
